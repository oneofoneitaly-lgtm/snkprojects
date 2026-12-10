using Avalonia.Media;
using Avalonia.Media.Imaging;
using System.Collections.Generic;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Text.Json.Serialization;

namespace SNKProjects;

public abstract class Observable : INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;
    protected void Set<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return;
        field = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
    }
    protected void Raise(params string[] names)
    {
        foreach (var n in names) PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(n));
    }
}

/** voce del catalogo (catalog.json pubblicato nella release GitHub) */
public class CatalogEntry
{
    [JsonPropertyName("id")] public string Id { get; set; } = "";
    [JsonPropertyName("name")] public string Name { get; set; } = "";
    [JsonPropertyName("tagline")] public string Tagline { get; set; } = "";
    [JsonPropertyName("description")] public string Description { get; set; } = "";
    [JsonPropertyName("tags")] public List<string> Tags { get; set; } = new();
    [JsonPropertyName("version")] public string Version { get; set; } = "1.0.0";
    [JsonPropertyName("asset")] public string Asset { get; set; } = "";
    [JsonPropertyName("image")] public string Image { get; set; } = "";
    [JsonPropertyName("bundle")] public string Bundle { get; set; } = "";
    [JsonPropertyName("category")] public string Category { get; set; } = "";
    [JsonPropertyName("new")] public bool IsNew { get; set; }
    [JsonPropertyName("open")] public List<string> Open { get; set; } = new();
    [JsonPropertyName("use")] public List<string> Use { get; set; } = new();
    [JsonPropertyName("setup")] public List<string> Setup { get; set; } = new();
}

public class LauncherInfo
{
    [JsonPropertyName("version")] public string Version { get; set; } = "0.0.0";
    [JsonPropertyName("asset")] public string Asset { get; set; } = "SNKProjects.exe";
}

public class Catalog
{
    [JsonPropertyName("launcher")] public LauncherInfo? Launcher { get; set; }
    [JsonPropertyName("plugins")] public List<CatalogEntry> Plugins { get; set; } = new();
    [JsonPropertyName("news")] public List<NewsEntry> News { get; set; } = new();
}

public class NewsEntry
{
    [JsonPropertyName("date")] public string Date { get; set; } = "";
    [JsonPropertyName("title")] public string Title { get; set; } = "";
    [JsonPropertyName("text")] public string Text { get; set; } = "";
}

public class PluginItem : Observable
{
    public PluginItem(CatalogEntry e) { Entry = e; }
    public CatalogEntry Entry { get; }
    public string Name => Entry.Name;
    public string Tagline => Entry.Tagline.ToUpperInvariant();
    public string Description => Entry.Description;
    public List<string> Tags => Entry.Tags;
    public bool IsNew => Entry.IsNew;
    public string CategoryLabel => Entry.Category switch { "voce" => "VOCE", "mix" => "MIX E MASTER", "creativo" => "CREATIVI", _ => "" };

    /** guida: come si installa / si apre / si usa / si imposta */
    public string InstallGuide =>
        $"1.  Premi il pulsante Installa qui sopra: {Entry.Name} viene copiato da solo nella cartella dei plugin di FL Studio.\n" +
        "2.  Se FL Studio era aperto, chiudilo e riaprilo.\n" +
        "3.  Solo la prima volta: in FL Studio vai su Opzioni > Gestisci plugin > Trova plugin.";
    public string OpenGuide => Entry.Open.Count > 0 ? Numbered(Entry.Open) : Numbered(new[] {
        "Nel Mixer clicca su una traccia, poi su uno slot vuoto degli effetti (a destra).",
        $"Scegli {Entry.Name} dalla lista (cartella SNK Projects): si apre la finestra del plugin.",
        "Puoi ingrandire o rimpicciolire la finestra trascinando l'angolo in basso a destra." });
    public string UseGuide => Numbered(Entry.Use);
    public string SetupGuide => Numbered(Entry.Setup);
    public bool HasGuide => Entry.Use.Count > 0 || Entry.Setup.Count > 0;
    static string Numbered(IEnumerable<string> lines)
    {
        var sb = new System.Text.StringBuilder(); int i = 1;
        foreach (var l in lines) { if (i > 1) sb.Append('\n'); sb.Append(i++).Append(".  ").Append(l); }
        return sb.ToString();
    }

    bool guideOpen;
    public bool GuideOpen { get => guideOpen; set { Set(ref guideOpen, value); Raise(nameof(GuideButtonText)); } }
    public string GuideButtonText => GuideOpen ? "Chiudi guida" : "Guida e anteprima";
    Bitmap? preview; public Bitmap? Preview { get => preview; set => Set(ref preview, value); }

    Bitmap? thumb; public Bitmap? Thumb { get => thumb; set => Set(ref thumb, value); }

    string? installedVersion;
    public string? InstalledVersion { get => installedVersion; set { Set(ref installedVersion, value); RaiseState(); } }

    bool isBusy; public bool IsBusy { get => isBusy; set { Set(ref isBusy, value); RaiseState(); } }
    double progress; public double Progress { get => progress; set => Set(ref progress, value); }
    string progressText = ""; public string ProgressText { get => progressText; set => Set(ref progressText, value); }
    string? error; public string? Error { get => error; set { Set(ref error, value); RaiseState(); } }

    public bool IsInstalled => InstalledVersion != null;
    public bool HasUpdate => IsInstalled && Launcher.CompareVersions(Entry.Version, InstalledVersion!) > 0;
    public bool CanAct => !IsBusy && (!IsInstalled || HasUpdate);

    public string ButtonText => IsBusy ? "Attendere..." : !IsInstalled ? "Installa" : HasUpdate ? "Aggiorna" : "Installato";
    public string StatusText =>
        Error != null ? "Errore: " + Error :
        IsBusy ? "Installazione in corso" :
        !IsInstalled ? $"Non installato  ·  versione {Entry.Version}" :
        HasUpdate ? $"Installata {InstalledVersion}  ·  disponibile {Entry.Version}" :
        $"Installato  ·  versione {InstalledVersion}  ·  aggiornato";
    public IBrush StatusDot => new SolidColorBrush(Color.Parse(
        Error != null ? "#B0B0B0" : IsInstalled && !HasUpdate ? "#EDEDED" : IsInstalled ? "#9A9A9A" : "#4A4A4A"));

    void RaiseState() => Raise(nameof(IsInstalled), nameof(HasUpdate), nameof(CanAct), nameof(ButtonText),
                               nameof(StatusText), nameof(StatusDot));
}
