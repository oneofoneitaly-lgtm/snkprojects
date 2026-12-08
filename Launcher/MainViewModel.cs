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
    public string PageTitle => OnlyInstalled ? "Installati" : "Catalogo";
    public string CountText => Plugins.Count == 1 ? "1 plugin" : $"{Plugins.Count} plugin";
    public bool IsEmpty => Plugins.Count == 0;
    public string EmptyText => OnlyInstalled ? "Nessun plugin installato." : "Catalogo in caricamento...";

    // ---------------- aggiornamento launcher
    bool updateVisible; public bool UpdateVisible { get => updateVisible; set => Set(ref updateVisible, value); }
    string updateText = ""; public string UpdateText { get => updateText; set => Set(ref updateText, value); }
    double updateProgress; public double UpdateProgress { get => updateProgress; set => Set(ref updateProgress, value); }

    /** chiamato quando l'aggiornamento del launcher e' pronto: la finestra si chiude e riparte */
    public Action? RequestRestart;

    public async Task LoadAsync(bool autoUpdate = true)
    {
        if (all.Any(p => p.IsBusy) || UpdateVisible && UpdateProgress > 0) return;   // non interrompere un'installazione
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

        foreach (var p in all.Where(p => p.HasUpdate && !p.IsBusy).ToList())
        {
            if (Launcher.IsFlRunning())
            {
                p.Error = "chiudi FL Studio per aggiornare";
                continue;
            }
            await InstallAsync(p);
        }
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
            Raise(nameof(CountText));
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
        foreach (var p in all.Where(p => !OnlyInstalled || p.IsInstalled)) Plugins.Add(p);
        Raise(nameof(PageTitle), nameof(CountText), nameof(IsEmpty), nameof(EmptyText));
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
