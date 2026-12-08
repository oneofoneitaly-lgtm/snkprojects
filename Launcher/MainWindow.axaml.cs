using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;
using System;

namespace SNKProjects;

public partial class MainWindow : Window
{
    MainViewModel Vm => (MainViewModel)DataContext!;

    public MainWindow() : this(null) { }

    public MainWindow(MainViewModel? demo)
    {
        InitializeComponent();
        DataContext = demo ?? new MainViewModel();
        if (demo == null) Opened += async (_, _) => await Vm.LoadAsync();
    }

    async void Install_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not PluginItem p) return;
        p.Error = null; p.IsBusy = true; p.Progress = 0; p.ProgressText = "Connessione...";
        var prog = new Progress<(double pct, string text)>(v => { p.Progress = v.pct; p.ProgressText = v.text; });
        try
        {
            await Launcher.InstallAsync(p.Entry, prog);
            p.InstalledVersion = p.Entry.Version;
            p.IsBusy = false;
            await ShowMessage($"{p.Name} installato!",
                Vm.FlFound
                    ? "Apri FL Studio: lo trovi nella lista degli effetti (Mixer › slot › SNK Projects › " + p.Name + ").\n\n" +
                      "Se non compare, solo la prima volta: Opzioni › Gestisci plugin › Trova plugin."
                    : "Il plugin è nella cartella VST3 di sistema. Installa o apri FL Studio e cercalo tra gli effetti.");
        }
        catch (Exception ex)
        {
            p.IsBusy = false;
            p.Error = ex.Message;
            await ShowMessage("Installazione non riuscita", ex.Message);
        }
    }

    async void Uninstall_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not PluginItem p) return;
        try { Launcher.Uninstall(p.Entry); p.InstalledVersion = null; p.Error = null; }
        catch (Exception ex) { await ShowMessage("Impossibile disinstallare", ex.Message); }
    }

    void OpenFl_Click(object? s, RoutedEventArgs e) { if (Vm.Fl != null) Launcher.OpenFl(Vm.Fl); }
    void ShowInstalled_Click(object? s, RoutedEventArgs e) => Vm.ToggleInstalled();
    async void Refresh_Click(object? s, RoutedEventArgs e) => await Vm.LoadAsync();

    async void Help_Click(object? s, RoutedEventArgs e) => await ShowMessage("Come funziona",
        "1. Premi \"Scarica e installa\" sul plugin.\n" +
        "2. SNK Projects lo scarica e lo mette in " + Launcher.InstallDir + "\n" +
        "3. Apri FL Studio: il plugin è tra gli effetti (VST3).\n\n" +
        "Se FL Studio era già aperto, chiudilo e riaprilo. La prima volta potrebbe servire " +
        "Opzioni › Gestisci plugin › Trova plugin.");

    System.Threading.Tasks.Task ShowMessage(string title, string text)
    {
        var ok = new Button { Content = "OK", Classes = { "primary" }, HorizontalAlignment = HorizontalAlignment.Right, MinWidth = 90, HorizontalContentAlignment = HorizontalAlignment.Center };
        var dlg = new Window
        {
            Title = title, Width = 460, SizeToContent = SizeToContent.Height, CanResize = false,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            Background = (IBrush)this.FindResource("Card")!,
            Content = new StackPanel
            {
                Margin = new Avalonia.Thickness(24), Spacing = 14,
                Children =
                {
                    new TextBlock { Text = title, FontSize = 18, FontWeight = FontWeight.Bold },
                    new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap, Foreground = (IBrush)this.FindResource("Dim")! },
                    ok
                }
            }
        };
        ok.Click += (_, _) => dlg.Close();
        return dlg.ShowDialog(this);
    }
}
