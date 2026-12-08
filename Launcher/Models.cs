using Avalonia.Media;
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
    [JsonPropertyName("glyph")] public string Glyph { get; set; } = "S";
    [JsonPropertyName("tagline")] public string Tagline { get; set; } = "";
    [JsonPropertyName("description")] public string Description { get; set; } = "";
    [JsonPropertyName("version")] public string Version { get; set; } = "1.0.0";
    [JsonPropertyName("asset")] public string Asset { get; set; } = "";
    [JsonPropertyName("bundle")] public string Bundle { get; set; } = "";
}

public class Catalog
{
    [JsonPropertyName("plugins")] public List<CatalogEntry> Plugins { get; set; } = new();
}

public class PluginItem : Observable
{
    public PluginItem(CatalogEntry e) { Entry = e; }
    public CatalogEntry Entry { get; }
    public string Name => Entry.Name;
    public string Glyph => Entry.Glyph;
    public string Tagline => Entry.Tagline;
    public string Description => Entry.Description;

    string? installedVersion;
    public string? InstalledVersion
    {
        get => installedVersion;
        set { Set(ref installedVersion, value); RaiseState(); }
    }

    bool isBusy; public bool IsBusy { get => isBusy; set { Set(ref isBusy, value); RaiseState(); } }
    double progress; public double Progress { get => progress; set => Set(ref progress, value); }
    string progressText = ""; public string ProgressText { get => progressText; set => Set(ref progressText, value); }
    string? error; public string? Error { get => error; set { Set(ref error, value); RaiseState(); } }

    public bool IsInstalled => InstalledVersion != null;
    public bool HasUpdate => IsInstalled && Launcher.CompareVersions(Entry.Version, InstalledVersion!) > 0;
    public bool CanAct => !IsBusy && (!IsInstalled || HasUpdate);

    public string ButtonText => IsBusy ? "Installazione..." : !IsInstalled ? "Scarica e installa" : HasUpdate ? "Aggiorna" : "Installato ✓";
    public string StatusText => Error != null ? "Errore" : IsBusy ? "In corso" : !IsInstalled ? "Non installato" : HasUpdate ? "Aggiornamento" : "Installato";
    public IBrush StatusBg => new SolidColorBrush(Color.Parse(Error != null ? "#33FF2E4D" : !IsInstalled ? "#22FFFFFF" : HasUpdate ? "#33FF8A3D" : "#2235D07F"));
    public IBrush StatusFg => new SolidColorBrush(Color.Parse(Error != null ? "#FF6B80" : !IsInstalled ? "#B0B0BC" : HasUpdate ? "#FFAA70" : "#4BE08F"));
    public string VersionText => IsInstalled ? $"Installata v{InstalledVersion}  ·  ultima v{Entry.Version}" : $"Versione {Entry.Version}  ·  VST3 64-bit";

    void RaiseState() => Raise(nameof(IsInstalled), nameof(HasUpdate), nameof(CanAct), nameof(ButtonText),
                               nameof(StatusText), nameof(StatusBg), nameof(StatusFg), nameof(VersionText));
}
