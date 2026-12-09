using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net.Http;
using System.Text.Json;
using System.Threading.Tasks;

namespace SNKProjects;

/** download, installazione nella cartella VST3 e rilevamento di FL Studio */
public static class Launcher
{
    // sostituito automaticamente da GitHub Actions con "utente/repository"
    public const string Repo = "__REPO__";
    public static bool RepoConfigured => !Repo.StartsWith("__");
    static string ReleaseBase => $"https://github.com/{Repo}/releases/latest/download/";

    static readonly HttpClient http = CreateClient();
    static HttpClient CreateClient()
    {
        var c = new HttpClient { Timeout = TimeSpan.FromMinutes(10) };
        c.DefaultRequestHeaders.UserAgent.ParseAdd("SNK-Projects-Launcher/1.0");
        return c;
    }

    // ------------------------------------------------------------------ cartelle
    public static string Vst3Root =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles), "VST3");
    public static string InstallDir => Path.Combine(Vst3Root, "SNK Projects");
    static string DataDir => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), "SNK Projects");
    static string InstalledFile => Path.Combine(DataDir, "installed.json");

    // ------------------------------------------------------------------ catalogo
    public static Catalog EmbeddedCatalog() => new()
    {
        Plugins =
        {
            new CatalogEntry
            {
                Id = "snk-tune", Name = "SNK Tune", Version = "1.0.0",
                Tagline = "Effetto  ·  Correzione intonazione",
                Description = "Autotune in tempo reale con grafico del pitch. Riconosce il tipo di voce e la tonalità del brano, " +
                              "dalla correzione naturale all'effetto robotico. Confronto immediato tra originale e corretto.",
                Tags = { "VST3", "64-bit", "FL Studio 12 - 2025", "Stereo / Mono" },
                Asset = "SNKTune-VST3-win64.zip", Image = "snk-tune.png", Bundle = "SNK Tune.vst3"
            }
        }
    };

    /** immagine del plugin: inclusa nel programma oppure scaricata dalla release */
    public static async Task<byte[]?> LoadImageAsync(CatalogEntry e)
    {
        if (string.IsNullOrEmpty(e.Image)) return null;
        try
        {
            var uri = new Uri($"avares://SNKProjects/Assets/plugins/{e.Image}");
            if (Avalonia.Platform.AssetLoader.Exists(uri))
            {
                using var s = Avalonia.Platform.AssetLoader.Open(uri);
                using var ms = new MemoryStream(); await s.CopyToAsync(ms); return ms.ToArray();
            }
            if (RepoConfigured) return await http.GetByteArrayAsync(ReleaseBase + e.Image);
        }
        catch { }
        return null;
    }

    /** anteprima grande del plugin (incorporata nel programma) */
    public static async Task<byte[]?> LoadPreviewAsync(CatalogEntry e)
    {
        if (string.IsNullOrEmpty(e.Image)) return null;
        try
        {
            var uri = new Uri($"avares://SNKProjects/Assets/preview/{e.Image}");
            if (Avalonia.Platform.AssetLoader.Exists(uri))
            {
                using var s = Avalonia.Platform.AssetLoader.Open(uri);
                using var ms = new MemoryStream(); await s.CopyToAsync(ms); return ms.ToArray();
            }
        }
        catch { }
        return await LoadImageAsync(e);
    }

    // ------------------------------------------------------------------ aggiornamento automatico del launcher
    public static Version AppVersion
    {
        get
        {
            var v = System.Reflection.Assembly.GetEntryAssembly()?.GetName().Version ?? new Version(1, 0, 0);
            return new Version(v.Major, v.Minor, Math.Max(0, v.Build));
        }
    }

    public static bool LauncherUpdateAvailable(Catalog c) =>
        RepoConfigured && c.Launcher != null && CompareVersions(c.Launcher.Version, AppVersion.ToString()) > 0
        && Environment.ProcessPath != null && OperatingSystem.IsWindows();

    /** scarica la nuova versione e la sostituisce al riavvio (il programma poi si chiude) */
    public static async Task DownloadAndApplyLauncherUpdateAsync(LauncherInfo info, IProgress<double> progress)
    {
        var current = Environment.ProcessPath!;
        var tmp = Path.Combine(Path.GetTempPath(), "SNKProjects_update");
        Directory.CreateDirectory(tmp);
        var newExe = Path.Combine(tmp, "SNKProjects.new.exe");

        using (var resp = await http.GetAsync(ReleaseBase + info.Asset, HttpCompletionOption.ResponseHeadersRead))
        {
            resp.EnsureSuccessStatusCode();
            var total = resp.Content.Headers.ContentLength ?? 0;
            await using var src = await resp.Content.ReadAsStreamAsync();
            await using var dst = File.Create(newExe);
            var buf = new byte[81920]; long done = 0; int n;
            while ((n = await src.ReadAsync(buf)) > 0)
            {
                await dst.WriteAsync(buf.AsMemory(0, n));
                done += n;
                if (total > 0) progress.Report(done * 100.0 / total);
            }
        }
        if (new FileInfo(newExe).Length < 1_000_000) throw new InvalidDataException("Aggiornamento non valido.");

        // script che aspetta la chiusura, sostituisce l'exe e lo riapre
        var pid = Environment.ProcessId;
        var cmd = Path.Combine(tmp, "update.cmd");
        File.WriteAllText(cmd,
            "@echo off\r\n" +
            ":wait\r\n" +
            $"tasklist /FI \"PID eq {pid}\" | find \"{pid}\" >nul && (ping -n 2 127.0.0.1 >nul & goto wait)\r\n" +
            $"move /Y \"{newExe}\" \"{current}\" >nul\r\n" +
            $"start \"\" \"{current}\"\r\n" +
            "del \"%~f0\"\r\n");
        Process.Start(new ProcessStartInfo("cmd.exe", $"/c \"{cmd}\"")
        {
            CreateNoWindow = true, UseShellExecute = false, WindowStyle = ProcessWindowStyle.Hidden
        });
    }

    public static async Task<Catalog> LoadCatalogAsync()
    {
        if (!RepoConfigured) return EmbeddedCatalog();
        try
        {
            var json = await http.GetStringAsync(ReleaseBase + "catalog.json");
            var c = JsonSerializer.Deserialize<Catalog>(json);
            if (c != null && c.Plugins.Count > 0) return c;
        }
        catch { /* offline: catalogo interno */ }
        return EmbeddedCatalog();
    }

    // ------------------------------------------------------------------ installati
    public static Dictionary<string, string> LoadInstalled()
    {
        try
        {
            if (File.Exists(InstalledFile))
                return JsonSerializer.Deserialize<Dictionary<string, string>>(File.ReadAllText(InstalledFile)) ?? new();
        }
        catch { }
        return new();
    }

    static void SaveInstalled(Dictionary<string, string> d)
    {
        Directory.CreateDirectory(DataDir);
        File.WriteAllText(InstalledFile, JsonSerializer.Serialize(d, new JsonSerializerOptions { WriteIndented = true }));
    }

    /** sincronizza: se l'utente ha cancellato il plugin a mano non risulta piu' installato */
    public static string? InstalledVersionOf(CatalogEntry e, Dictionary<string, string> d)
    {
        if (!Directory.Exists(Path.Combine(InstallDir, e.Bundle))) return null;
        return d.TryGetValue(e.Id, out var v) ? v : "?";
    }

    // ------------------------------------------------------------------ installazione
    public static async Task InstallAsync(CatalogEntry e, IProgress<(double pct, string text)> progress)
    {
        if (!RepoConfigured) throw new InvalidOperationException("Repository GitHub non configurato in questa build.");

        var tmp = Path.Combine(Path.GetTempPath(), "SNKProjects_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tmp);
        try
        {
            // 1. download
            var zipPath = Path.Combine(tmp, e.Asset);
            using (var resp = await http.GetAsync(ReleaseBase + e.Asset, HttpCompletionOption.ResponseHeadersRead))
            {
                resp.EnsureSuccessStatusCode();
                var total = resp.Content.Headers.ContentLength ?? 0;
                await using var src = await resp.Content.ReadAsStreamAsync();
                await using var dst = File.Create(zipPath);
                var buf = new byte[81920]; long done = 0; int n;
                while ((n = await src.ReadAsync(buf)) > 0)
                {
                    await dst.WriteAsync(buf.AsMemory(0, n));
                    done += n;
                    var pct = total > 0 ? done * 85.0 / total : 40;
                    progress.Report((pct, $"Download  {done / 1048576.0:0.0} MB" + (total > 0 ? $" / {total / 1048576.0:0.0} MB" : "")));
                }
            }

            // 2. estrazione
            progress.Report((88, "Estrazione..."));
            var ex = Path.Combine(tmp, "x");
            ZipFile.ExtractToDirectory(zipPath, ex);
            var bundle = Directory.GetDirectories(ex, e.Bundle, SearchOption.AllDirectories).FirstOrDefault()
                         ?? throw new InvalidDataException("Pacchetto del plugin non valido.");

            // 3. copia nella cartella VST3 di sistema (letta da FL Studio)
            progress.Report((94, "Installazione in FL Studio..."));
            var target = Path.Combine(InstallDir, e.Bundle);
            RemoveOrMoveAside(target);
            // eventuali copie vecchie messe a mano direttamente nella cartella VST3
            RemoveOrMoveAside(Path.Combine(Vst3Root, e.Bundle));
            CopyDir(bundle, target);

            var d = LoadInstalled(); d[e.Id] = e.Version; SaveInstalled(d);
            progress.Report((100, "Fatto!"));
        }
        finally
        {
            try { Directory.Delete(tmp, true); } catch { }
        }
    }

    /** cancella una cartella; se FL la tiene bloccata la rinomina (Windows lo permette) e la cancella al prossimo avvio */
    static void RemoveOrMoveAside(string dir)
    {
        if (!Directory.Exists(dir)) return;
        try { Directory.Delete(dir, true); return; } catch { }
        var trash = Path.Combine(DataDir, "old");   // fuori dalla cartella VST3: FL non la vede
        Directory.CreateDirectory(trash);
        Directory.Move(dir, Path.Combine(trash, Path.GetFileName(dir) + "." + Guid.NewGuid().ToString("N")));
    }

    /** pulizia delle versioni vecchie rimaste bloccate */
    public static void CleanupOld()
    {
        try
        {
            var trash = Path.Combine(DataDir, "old");   // fuori dalla cartella VST3: FL non la vede
            if (!Directory.Exists(trash)) return;
            foreach (var d in Directory.GetDirectories(trash)) { try { Directory.Delete(d, true); } catch { } }
            try { Directory.Delete(trash, false); } catch { }
        }
        catch { }
    }

    public static void Uninstall(CatalogEntry e)
    {
        var target = Path.Combine(InstallDir, e.Bundle);
        RemoveOrMoveAside(target);
        var d = LoadInstalled(); d.Remove(e.Id); SaveInstalled(d);
    }

    static void CopyDir(string from, string to)
    {
        Directory.CreateDirectory(to);
        foreach (var f in Directory.GetFiles(from)) File.Copy(f, Path.Combine(to, Path.GetFileName(f)), true);
        foreach (var dir in Directory.GetDirectories(from)) CopyDir(dir, Path.Combine(to, Path.GetFileName(dir)));
    }

    // ------------------------------------------------------------------ FL Studio
    public record FlInfo(string Name, string Exe);

    public static FlInfo? FindFlStudio()
    {
        var roots = new[]
        {
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
        };
        var found = new List<FlInfo>();
        foreach (var r in roots.Where(r => !string.IsNullOrEmpty(r)))
        {
            var il = Path.Combine(r, "Image-Line");
            if (!Directory.Exists(il)) continue;
            foreach (var dir in Directory.GetDirectories(il, "FL Studio*"))
            {
                var exe = new[] { "FL64.exe", "FL.exe" }.Select(x => Path.Combine(dir, x)).FirstOrDefault(File.Exists);
                if (exe != null) found.Add(new FlInfo(Path.GetFileName(dir), exe));
            }
        }
        // la versione piu' recente (FL Studio 2025 > 2024 > 21 > 20 ...)
        return found.OrderByDescending(f => new string(f.Name.Where(char.IsDigit).ToArray()).PadLeft(4, '0')).FirstOrDefault();
    }

    public static bool IsFlRunning() =>
        Process.GetProcessesByName("FL64").Length > 0 || Process.GetProcessesByName("FL").Length > 0;

    public static void OpenFl(FlInfo fl) =>
        Process.Start(new ProcessStartInfo(fl.Exe) { UseShellExecute = true, WorkingDirectory = Path.GetDirectoryName(fl.Exe) });

    // ------------------------------------------------------------------ util
    public static int CompareVersions(string a, string b)
    {
        if (b == "?") return 1;
        Version.TryParse(a, out var va); Version.TryParse(b, out var vb);
        if (va == null || vb == null) return string.Compare(a, b, StringComparison.Ordinal);
        return va.CompareTo(vb);
    }
}
