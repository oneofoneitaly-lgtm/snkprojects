using Avalonia.Media;
using Avalonia.Media.Imaging;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Linq;
using System.Threading.Tasks;

namespace SNKProjects;

public class MainViewModel : Observable
{
    public ObservableCollection<PluginItem> Plugins { get; } = new();
    List<PluginItem> all = new();
    Catalog? catalog;

    // ---------------- FL Studio / barra di stato
    public Launcher.FlInfo? Fl { get; private set; }
    public bool FlFound => Fl != null;
    public string FlStatus => Fl != null ? Fl.Name + " rilevato" : "FL Studio non rilevato";
    public IBrush FlDot => new SolidColorBrush(Color.Parse(Fl != null ? "#EDEDED" : "#4A4A4A"));
    public string Vst3Path => Launcher.InstallDir;
    public string AppVersionText => "SNK Projects " + Launcher.AppVersion;

    // ---------------- pagina
    bool onlyInstalled;
    public bool OnlyInstalled { get => onlyInstalled; set { Set(ref onlyInstalled, value); ApplyFilter(); } }
    string search = "";
    public string Search { get => search; set { Set(ref search, value); ApplyFilter(); } }
    string category = "all";
    public string Category
    {
        get => category;
        set { Set(ref category, value); Raise(nameof(CatAll), nameof(CatVoice), nameof(CatMix), nameof(CatCreative)); ApplyFilter(); }
    }
    public bool CatAll => Category == "all";
    public bool CatVoice => Category == "voce";
    public bool CatMix => Category == "mix";
    public bool CatCreative => Category == "creativo";
    public string StatsText =>
        $"{all.Count} plugin disponibili   ·   {all.Count(p => p.IsInstalled)} installati   ·   {all.Count(p => p.HasUpdate)} da aggiornare";
    public bool CanInstallAll => all.Any(p => p.CanAct);
    public string InstallAllText => all.Any(p => p.HasUpdate) && all.All(p => p.IsInstalled || p.IsBusy) ? "Aggiorna tutti" : "Installa tutti";

    public async Task<int> InstallAllAsync()
    {
        int ok = 0;
        foreach (var p in all.Where(p => p.CanAct).ToList())
            if (await InstallAsync(p)) ok++;
        return ok;
    }

    public string PageTitle => OnlyInstalled ? "Installati" : "Catalogo";
    public string CountText => Plugins.Count == 1 ? "1 plugin" : $"{Plugins.Count} plugin";
    public bool IsEmpty => Plugins.Count == 0;
    public string EmptyText => OnlyInstalled ? "Nessun plugin installato." : all.Count > 0 ? "Nessun plugin corrisponde alla ricerca." : "Catalogo in caricamento...";

    // ---------------- aggiornamento launcher
    bool updateVisible; public bool UpdateVisible { get => updateVisible; set => Set(ref updateVisible, value); }
    string updateText = ""; public string UpdateText { get => updateText; set => Set(ref updateText, value); }
    double updateProgress; public double UpdateProgress { get => updateProgress; set => Set(ref updateProgress, value); }

    // ---------------- account
    bool isLocked = true;
    public bool IsLocked { get => isLocked; set { Set(ref isLocked, value); Raise(nameof(BlurRadius), nameof(IsUnlocked)); } }
    public bool IsUnlocked => !IsLocked;
    public double BlurRadius => IsLocked ? 26 : 0;
    string userEmail = ""; public string UserEmail { get => userEmail; set => Set(ref userEmail, value); }

    // fasi: choice (lucchetto + due pulsanti), login, register, reset
    string stage = "choice";
    public string Stage
    {
        get => stage;
        set
        {
            Set(ref stage, value); AuthError = ""; AuthInfo = "";
            Raise(nameof(ShowChoice), nameof(ShowForm), nameof(IsRegister), nameof(IsLogin), nameof(IsReset),
                  nameof(ShowPassword), nameof(FormTitle), nameof(SubmitText), nameof(SwitchText));
        }
    }
    public bool ShowChoice => Stage == "choice";
    public bool ShowForm => Stage != "choice";
    public bool IsRegister => Stage == "register";
    public bool IsLogin => Stage == "login";
    public bool IsReset => Stage == "reset";
    public bool ShowPassword => Stage != "reset";
    public string FormTitle => Stage switch { "register" => "Crea il tuo account", "reset" => "Recupera password", _ => "Accedi" };
    public string SubmitText => Stage switch { "register" => "Crea account", "reset" => "Invia email di recupero", _ => "Accedi" };
    public string SwitchText => Stage == "register" ? "Hai già un account? Accedi" : "Non hai un account? Registrati";

    string email = ""; public string Email { get => email; set => Set(ref email, value); }
    string password = ""; public string Password { get => password; set => Set(ref password, value); }
    string password2 = ""; public string Password2 { get => password2; set => Set(ref password2, value); }
    string authError = ""; public string AuthError { get => authError; set { Set(ref authError, value); Raise(nameof(HasAuthError)); } }
    public bool HasAuthError => AuthError.Length > 0;
    string authInfo = ""; public string AuthInfo { get => authInfo; set { Set(ref authInfo, value); Raise(nameof(HasAuthInfo)); } }
    public bool HasAuthInfo => AuthInfo.Length > 0;
    bool authBusy; public bool AuthBusy { get => authBusy; set { Set(ref authBusy, value); Raise(nameof(AuthIdle)); } }
    public bool AuthIdle => !AuthBusy;

    public async Task InitAuthAsync()
    {
        // servizio account non ancora configurato: niente blocco, altrimenti nessuno potrebbe entrare
        if (!Auth.Configured) { IsLocked = false; return; }
        var s = await Auth.RestoreAsync();
        if (s != null) Unlock(s);
    }

    void Unlock(Auth.Session s)
    {
        UserEmail = s.Email;
        Password = Password2 = "";
        IsLocked = false;
        _ = AutoUpdateAsync();
    }

    public async Task SubmitAuthAsync()
    {
        AuthError = ""; AuthInfo = "";
        if (!Email.Contains('@') || !Email.Contains('.')) { AuthError = "Inserisci un'email valida."; return; }
        if (Stage != "reset" && Password.Length < 6) { AuthError = "La password deve avere almeno 6 caratteri."; return; }
        if (Stage == "register" && Password != Password2) { AuthError = "Le due password non coincidono."; return; }
        AuthBusy = true;
        try
        {
            switch (Stage)
            {
                case "register": Unlock(await Auth.SignUpAsync(Email, Password)); break;
                case "login":    Unlock(await Auth.SignInAsync(Email, Password)); break;
                case "reset":
                    await Auth.SendPasswordResetAsync(Email);
                    AuthInfo = "Ti abbiamo mandato un'email per reimpostare la password.";
                    break;
            }
        }
        catch (AuthException ex) { AuthError = ex.Message; }
        catch (Exception) { AuthError = "Nessuna connessione. Controlla internet e riprova."; }
        finally { AuthBusy = false; }
    }

    public void SignOut()
    {
        Auth.SignOut();
        UserEmail = "";
        Stage = "choice";
        IsLocked = true;
    }

    /** chiamato quando l'aggiornamento del launcher e' pronto: la finestra si chiude e riparte */
    public Action? RequestRestart;

    public async Task LoadAsync(bool autoUpdate = true)
    {
        if (all.Any(p => p.IsBusy) || UpdateVisible && UpdateProgress > 0) return;   // non interrompere un'installazione
        Launcher.CleanupOld();
        Fl = Launcher.FindFlStudio();
        Raise(nameof(FlFound), nameof(FlStatus), nameof(FlDot));

        catalog = await Launcher.LoadCatalogAsync();
        var inst = Launcher.LoadInstalled();
        all = catalog.Plugins.Select(e => new PluginItem(e) { InstalledVersion = Launcher.InstalledVersionOf(e, inst) }).ToList();
        ApplyFilter();
        foreach (var p in all) _ = LoadThumbAsync(p);

        if (autoUpdate) await AutoUpdateAsync();
    }

    static async Task LoadThumbAsync(PluginItem p)
    {
        var bytes = await Launcher.LoadImageAsync(p.Entry);
        if (bytes == null) return;
        try { p.Thumb = new Bitmap(new MemoryStream(bytes)); } catch { }
    }

    public static async Task LoadPreviewAsync(PluginItem p)
    {
        if (p.Preview != null) return;
        var bytes = await Launcher.LoadPreviewAsync(p.Entry);
        if (bytes == null) return;
        try { p.Preview = new Bitmap(new MemoryStream(bytes)); } catch { }
    }

    /** 1) aggiorna il launcher  2) aggiorna i plugin gia' installati */
    public async Task AutoUpdateAsync()
    {
        if (catalog == null) return;

        if (catalog.Launcher != null && Launcher.LauncherUpdateAvailable(catalog))
        {
            UpdateVisible = true;
            UpdateText = $"Aggiornamento di SNK Projects alla versione {catalog.Launcher.Version}...";
            try
            {
                await Launcher.DownloadAndApplyLauncherUpdateAsync(catalog.Launcher,
                    new Progress<double>(v => UpdateProgress = v));
                UpdateText = "Riavvio in corso...";
                RequestRestart?.Invoke();
                return;
            }
            catch (Exception ex)
            {
                UpdateText = "Aggiornamento del programma non riuscito: " + ex.Message;
                UpdateProgress = 0;
            }
        }

        if (IsLocked) return;
        foreach (var p in all.Where(p => p.HasUpdate && !p.IsBusy).ToList())
            await InstallAsync(p);
    }

    public async Task<bool> InstallAsync(PluginItem p)
    {
        p.Error = null; p.IsBusy = true; p.Progress = 0; p.ProgressText = "Connessione...";
        var prog = new Progress<(double pct, string text)>(v => { p.Progress = v.pct; p.ProgressText = v.text; });
        try
        {
            await Launcher.InstallAsync(p.Entry, prog);
            p.InstalledVersion = p.Entry.Version;
            return true;
        }
        catch (Exception ex)
        {
            p.Error = ex.Message;
            return false;
        }
        finally
        {
            p.IsBusy = false;
            Raise(nameof(CountText), nameof(StatsText), nameof(CanInstallAll), nameof(InstallAllText));
        }
    }

    public void Uninstall(PluginItem p)
    {
        Launcher.Uninstall(p.Entry);
        p.InstalledVersion = null; p.Error = null;
        ApplyFilter();
    }

    void ApplyFilter()
    {
        Plugins.Clear();
        var q = Search.Trim();
        foreach (var p in all.Where(p => (!OnlyInstalled || p.IsInstalled)
                                      && (Category == "all" || p.Entry.Category == Category)
                                      && (q.Length == 0 || p.Name.Contains(q, StringComparison.OrdinalIgnoreCase)
                                          || p.Entry.Tagline.Contains(q, StringComparison.OrdinalIgnoreCase)
                                          || p.Description.Contains(q, StringComparison.OrdinalIgnoreCase))))
            Plugins.Add(p);
        Raise(nameof(PageTitle), nameof(CountText), nameof(IsEmpty), nameof(EmptyText), nameof(StatsText), nameof(CanInstallAll), nameof(InstallAllText));
    }

    /** dati di esempio usati solo per l'anteprima */
    public static MainViewModel CreateDemo()
    {
        var vm = new MainViewModel { Fl = new Launcher.FlInfo("FL Studio 2024", "") };
        vm.catalog = Launcher.EmbeddedCatalog();
        vm.all = vm.catalog.Plugins.Select(e => new PluginItem(e)).ToList();
        vm.ApplyFilter();
        return vm;
    }
}
