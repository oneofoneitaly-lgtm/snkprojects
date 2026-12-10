using System;
using System.IO;
using System.Net.Http;
using System.Net.Http.Json;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;

namespace SNKProjects;

/**
    Account SNK Projects (email + password) tramite Firebase Authentication.
    La chiave web di Firebase (progetto snk-projects) e' pubblica per natura: la protezione
    e' data dalle regole di Firebase, non dal segreto della chiave.
    La sessione resta salvata sul PC, cifrata con l'account Windows (DPAPI).
*/
public static class Auth
{
    public const string ApiKey = "AIzaSyCE4Kmn-mtgrSODkaHAt8O3mOtNzZPu9i0";
    public static bool Configured => !ApiKey.StartsWith("__");

    static readonly HttpClient http = new() { Timeout = TimeSpan.FromSeconds(20) };
    static string SessionFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "SNK Projects", "session.dat");

    public record Session(string Email, string RefreshToken);

    class FirebaseReply
    {
        [JsonPropertyName("email")] public string? Email { get; set; }
        [JsonPropertyName("refreshToken")] public string? RefreshToken { get; set; }
        [JsonPropertyName("refresh_token")] public string? RefreshToken2 { get; set; }
        [JsonPropertyName("user_id")] public string? UserId { get; set; }
        [JsonPropertyName("idToken")] public string? IdToken { get; set; }
        [JsonPropertyName("id_token")] public string? IdToken2 { get; set; }
    }

    // ------------------------------------------------------------------ accesso / registrazione
    public static Task<Session> SignUpAsync(string email, string password) =>
        CallAsync("accounts:signUp", email, password);

    public static Task<Session> SignInAsync(string email, string password) =>
        CallAsync("accounts:signInWithPassword", email, password);

    static async Task<Session> CallAsync(string method, string email, string password)
    {
        EnsureConfigured();
        var resp = await http.PostAsJsonAsync(
            $"https://identitytoolkit.googleapis.com/v1/{method}?key={ApiKey}",
            new { email = email.Trim(), password, returnSecureToken = true });
        var body = await resp.Content.ReadAsStringAsync();
        if (!resp.IsSuccessStatusCode) throw new AuthException(Translate(body));
        var r = JsonSerializer.Deserialize<FirebaseReply>(body)!;
        var s = new Session(r.Email ?? email.Trim(), r.RefreshToken ?? "");
        Save(s);
        return s;
    }

    public static async Task SendPasswordResetAsync(string email)
    {
        EnsureConfigured();
        var resp = await http.PostAsJsonAsync(
            $"https://identitytoolkit.googleapis.com/v1/accounts:sendOobCode?key={ApiKey}",
            new { requestType = "PASSWORD_RESET", email = email.Trim() });
        if (!resp.IsSuccessStatusCode) throw new AuthException(Translate(await resp.Content.ReadAsStringAsync()));
    }

    /** all'avvio: sessione salvata ancora valida? (senza internet si entra lo stesso) */
    public static async Task<Session?> RestoreAsync()
    {
        var s = Load();
        if (s == null || !Configured) return null;
        try
        {
            var resp = await http.PostAsync($"https://securetoken.googleapis.com/v1/token?key={ApiKey}",
                new FormUrlEncodedContent(new[]
                {
                    new System.Collections.Generic.KeyValuePair<string, string>("grant_type", "refresh_token"),
                    new System.Collections.Generic.KeyValuePair<string, string>("refresh_token", s.RefreshToken)
                }));
            if (resp.IsSuccessStatusCode)
            {
                var r = JsonSerializer.Deserialize<FirebaseReply>(await resp.Content.ReadAsStringAsync());
                if (!string.IsNullOrEmpty(r?.RefreshToken2)) { s = s with { RefreshToken = r!.RefreshToken2! }; Save(s); }
                return s;
            }
            // account eliminato/disattivato o sessione revocata
            if ((int)resp.StatusCode is 400 or 401 or 403) { SignOut(); return null; }
            return s;
        }
        catch (HttpRequestException) { return s; }        // offline
        catch (TaskCanceledException) { return s; }
    }

    // ------------------------------------------------------------------ pagina account
    public record AccountInfo(string Email, bool EmailVerified, DateTime? Created, DateTime? LastLogin, string Id);

    static async Task<string> FreshIdTokenAsync()
    {
        EnsureConfigured();
        var s = Load() ?? throw new AuthException("Sessione scaduta: esci e accedi di nuovo.");
        var resp = await http.PostAsync($"https://securetoken.googleapis.com/v1/token?key={ApiKey}",
            new FormUrlEncodedContent(new[]
            {
                new System.Collections.Generic.KeyValuePair<string, string>("grant_type", "refresh_token"),
                new System.Collections.Generic.KeyValuePair<string, string>("refresh_token", s.RefreshToken)
            }));
        var body = await resp.Content.ReadAsStringAsync();
        if (!resp.IsSuccessStatusCode) throw new AuthException("Sessione scaduta: esci e accedi di nuovo.");
        var r = JsonSerializer.Deserialize<FirebaseReply>(body)!;
        if (!string.IsNullOrEmpty(r.RefreshToken2)) Save(s with { RefreshToken = r.RefreshToken2! });
        return r.IdToken2 ?? r.IdToken ?? throw new AuthException("Sessione scaduta: esci e accedi di nuovo.");
    }

    static DateTime? FromMillis(string? ms) =>
        long.TryParse(ms, out var v) && v > 0 ? DateTimeOffset.FromUnixTimeMilliseconds(v).LocalDateTime : null;

    public static async Task<AccountInfo> LookupAsync()
    {
        var token = await FreshIdTokenAsync();
        var resp = await http.PostAsJsonAsync($"https://identitytoolkit.googleapis.com/v1/accounts:lookup?key={ApiKey}", new { idToken = token });
        var body = await resp.Content.ReadAsStringAsync();
        if (!resp.IsSuccessStatusCode) throw new AuthException(Translate(body));
        var u = JsonDocument.Parse(body).RootElement.GetProperty("users")[0];
        string Str(string n) => u.TryGetProperty(n, out var v) ? v.GetString() ?? "" : "";
        return new AccountInfo(Str("email"), u.TryGetProperty("emailVerified", out var ev) && ev.GetBoolean(),
                               FromMillis(Str("createdAt")), FromMillis(Str("lastLoginAt")), Str("localId"));
    }

    public static async Task SendVerificationAsync()
    {
        var token = await FreshIdTokenAsync();
        var resp = await http.PostAsJsonAsync($"https://identitytoolkit.googleapis.com/v1/accounts:sendOobCode?key={ApiKey}",
            new { requestType = "VERIFY_EMAIL", idToken = token });
        if (!resp.IsSuccessStatusCode) throw new AuthException(Translate(await resp.Content.ReadAsStringAsync()));
    }

    /** cambia la password: richiede quella attuale (si rifa' l'accesso) */
    public static async Task ChangePasswordAsync(string email, string currentPassword, string newPassword)
    {
        EnsureConfigured();
        var r1 = await http.PostAsJsonAsync($"https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key={ApiKey}",
            new { email = email.Trim(), password = currentPassword, returnSecureToken = true });
        var b1 = await r1.Content.ReadAsStringAsync();
        if (!r1.IsSuccessStatusCode) throw new AuthException(Translate(b1));
        var token = JsonSerializer.Deserialize<FirebaseReply>(b1)!.IdToken ?? "";
        var r2 = await http.PostAsJsonAsync($"https://identitytoolkit.googleapis.com/v1/accounts:update?key={ApiKey}",
            new { idToken = token, password = newPassword, returnSecureToken = true });
        var b2 = await r2.Content.ReadAsStringAsync();
        if (!r2.IsSuccessStatusCode) throw new AuthException(Translate(b2));
        var r = JsonSerializer.Deserialize<FirebaseReply>(b2)!;
        Save(new Session(email.Trim(), r.RefreshToken ?? ""));
    }

    public static void SignOut()
    {
        try { if (File.Exists(SessionFile)) File.Delete(SessionFile); } catch { }
    }

    // ------------------------------------------------------------------ salvataggio cifrato
    static void Save(Session s)
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(SessionFile)!);
            var raw = Encoding.UTF8.GetBytes(JsonSerializer.Serialize(s));
            File.WriteAllBytes(SessionFile, OperatingSystem.IsWindows()
                ? ProtectedData.Protect(raw, null, DataProtectionScope.CurrentUser) : raw);
        }
        catch { }
    }

    static Session? Load()
    {
        try
        {
            if (!File.Exists(SessionFile)) return null;
            var raw = File.ReadAllBytes(SessionFile);
            if (OperatingSystem.IsWindows()) raw = ProtectedData.Unprotect(raw, null, DataProtectionScope.CurrentUser);
            return JsonSerializer.Deserialize<Session>(Encoding.UTF8.GetString(raw));
        }
        catch { return null; }
    }

    static void EnsureConfigured()
    {
        if (!Configured) throw new AuthException("Il servizio account non è ancora configurato in questa versione.");
    }

    static string Translate(string body)
    {
        var code = "";
        try { code = JsonDocument.Parse(body).RootElement.GetProperty("error").GetProperty("message").GetString() ?? ""; } catch { }
        return code switch
        {
            var c when c.StartsWith("EMAIL_EXISTS") => "Esiste già un account con questa email. Accedi.",
            var c when c.StartsWith("INVALID_EMAIL") => "Email non valida.",
            var c when c.StartsWith("WEAK_PASSWORD") => "Password troppo corta: almeno 6 caratteri.",
            var c when c.StartsWith("EMAIL_NOT_FOUND") => "Nessun account con questa email.",
            var c when c.StartsWith("INVALID_PASSWORD") => "Password errata.",
            var c when c.StartsWith("INVALID_LOGIN_CREDENTIALS") => "Email o password errate.",
            var c when c.StartsWith("USER_DISABLED") => "Questo account è stato disattivato.",
            var c when c.StartsWith("TOO_MANY_ATTEMPTS") => "Troppi tentativi. Riprova tra qualche minuto.",
            var c when c.StartsWith("MISSING_PASSWORD") => "Inserisci la password.",
            var c when c.StartsWith("OPERATION_NOT_ALLOWED") => "Accesso con email non attivo sul server.",
            _ => "Impossibile completare l'operazione. Controlla la connessione e riprova."
        };
    }
}

public class AuthException : Exception { public AuthException(string m) : base(m) { } }
