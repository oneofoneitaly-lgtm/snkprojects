using Avalonia.Media;
using System.Collections.ObjectModel;
using System.Linq;
using System.Threading.Tasks;

namespace SNKProjects;

public class MainViewModel : Observable
{
    public ObservableCollection<PluginItem> Plugins { get; } = new();
    ObservableCollection<PluginItem> all = new();

    public Launcher.FlInfo? Fl { get; private set; }
    public bool FlFound => Fl != null;
    public string FlStatus => Fl != null ? Fl.Name + " trovato" : "FL Studio non trovato";
    public IBrush FlDotColor => new SolidColorBrush(Color.Parse(Fl != null ? "#4BE08F" : "#FF6B80"));
    public string Vst3Path => "Plugin in: " + Launcher.InstallDir;

    string footer = "© SNK Projects";
    public string Footer { get => footer; set => Set(ref footer, value); }

    bool onlyInstalled;

    public async Task LoadAsync()
    {
        Fl = Launcher.FindFlStudio();
        Raise(nameof(FlFound), nameof(FlStatus), nameof(FlDotColor));
        Footer = "Caricamento catalogo...";
        var cat = await Launcher.LoadCatalogAsync();
        var inst = Launcher.LoadInstalled();
        all = new ObservableCollection<PluginItem>(cat.Plugins.Select(e =>
            new PluginItem(e) { InstalledVersion = Launcher.InstalledVersionOf(e, inst) }));
        ApplyFilter();
        Footer = $"© SNK Projects  ·  {all.Count} plugin nel catalogo" + (Launcher.RepoConfigured ? "" : "  ·  modalità offline");
    }

    public void ToggleInstalled() { onlyInstalled = !onlyInstalled; ApplyFilter(); }

    void ApplyFilter()
    {
        Plugins.Clear();
        foreach (var p in all.Where(p => !onlyInstalled || p.IsInstalled)) Plugins.Add(p);
    }

    /** dati finti usati solo per generare lo screenshot di anteprima */
    public static MainViewModel CreateDemo()
    {
        var vm = new MainViewModel { Fl = new Launcher.FlInfo("FL Studio 2024", "") };
        var cat = Launcher.EmbeddedCatalog();
        var tune = new PluginItem(cat.Plugins[0]) { IsBusy = true, Progress = 64, ProgressText = "Download  3.1 MB / 4.8 MB" };
        vm.all.Add(tune);
        vm.ApplyFilter();
        vm.Footer = "© SNK Projects  ·  1 plugin nel catalogo";
        return vm;
    }
}
