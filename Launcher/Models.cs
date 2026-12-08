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
}

public class PluginItem : Observable
{
    public PluginItem(CatalogEntry e) { Entry = e; }
    public CatalogEntry Entry { get; }
    public string Name => Entry.Name;
    public string Tagline => Entry.Tagline.ToUpperInvariant();
    public string Description => Entry.Description;
    public List<string> Tags => Entry.Tags;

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
