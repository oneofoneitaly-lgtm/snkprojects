using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;
using System;

namespace SNKProjects;

public partial class MainWindow : Window
{
    MainViewModel Vm => (MainViewModel)DataContext!;
    readonly DispatcherTimer updateTimer = new() { Interval = TimeSpan.FromMinutes(30) };

    public MainWindow() : this(null) { }

    public MainWindow(MainViewModel? demo)
    {
        InitializeComponent();
        var vm = demo ?? new MainViewModel();
        DataContext = vm;
        vm.RequestRestart = () => Dispatcher.UIThread.Post(() =>
        {
            if (Avalonia.Application.Current?.ApplicationLifetime is IClassicDesktopStyleApplicationLifetime d) d.Shutdown();
        });
        if (demo == null)
        {
            Opened += async (_, _) =>
            {
                await Vm.InitAuthAsync();
                await Vm.LoadAsync();
            };
            // mentre il programma resta aperto controlla gli aggiornamenti ogni 30 minuti
            updateTimer.Tick += async (_, _) => await Vm.LoadAsync();
            updateTimer.Start();
        }
    }

    void Cat_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is string c) Vm.Category = c;
    }

    async void InstallAll_Click(object? sender, RoutedEventArgs e)
    {
        var n = await Vm.InstallAllAsync();
        if (n > 0)
            await ShowMessage(n == 1 ? "1 plugin installato" : $"{n} plugin installati",
                "Chiudi e riapri FL Studio, poi caricali dagli slot del Mixer (cartella SNK Projects).\n\n" +
                "Se non compaiono, una sola volta: Opzioni > Gestisci plugin > Trova plugin.");
    }

    async void Guide_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not PluginItem p) return;
        p.GuideOpen = !p.GuideOpen;
        if (p.GuideOpen) await MainViewModel.LoadPreviewAsync(p);
    }

    async void Install_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not PluginItem p) return;
        if (await Vm.InstallAsync(p))
            await ShowMessage($"{p.Name} installato",
                "Apri FL Studio e caricalo da uno slot del Mixer: lo trovi come \"" + p.Name + "\" (SNK Projects).\n\n" +
                (SNKProjects.Launcher.IsFlRunning() ? "FL Studio è aperto: chiudilo e riaprilo per usare la nuova versione.\n\n" : "") +
                "Se non compare, una sola volta: Opzioni > Gestisci plugin > Trova plugin.\n\n" +
                "Gli aggiornamenti futuri verranno installati automaticamente.");
        else
            await ShowMessage("Installazione non riuscita", p.Error ?? "Errore sconosciuto.");
    }

    async void Uninstall_Click(object? sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not PluginItem p) return;
        try { Vm.Uninstall(p); }
        catch (Exception ex) { await ShowMessage("Impossibile disinstallare", ex.Message); }
    }

    void Register_Click(object? s, RoutedEventArgs e) => Vm.Stage = "register";
    void Login_Click(object? s, RoutedEventArgs e) => Vm.Stage = "login";
    void Back_Click(object? s, RoutedEventArgs e) => Vm.Stage = "choice";
    void Forgot_Click(object? s, RoutedEventArgs e) => Vm.Stage = "reset";
    void Switch_Click(object? s, RoutedEventArgs e) => Vm.Stage = Vm.IsRegister ? "login" : "register";
    async void Submit_Click(object? s, RoutedEventArgs e) => await Vm.SubmitAuthAsync();
    async void Field_KeyDown(object? s, Avalonia.Input.KeyEventArgs e)
    {
        if (e.Key == Avalonia.Input.Key.Enter) await Vm.SubmitAuthAsync();
    }
    void SignOut_Click(object? s, RoutedEventArgs e) => Vm.SignOut();

    void OpenFl_Click(object? s, RoutedEventArgs e) { if (Vm.Fl != null) SNKProjects.Launcher.OpenFl(Vm.Fl); }
    void TabAll_Click(object? s, RoutedEventArgs e) { Vm.Section = "plugins"; Vm.OnlyInstalled = false; }
    void TabInstalled_Click(object? s, RoutedEventArgs e) { Vm.Section = "plugins"; Vm.OnlyInstalled = true; }
    void TabNews_Click(object? s, RoutedEventArgs e) => Vm.Section = "news";
    void TabSite_Click(object? s, RoutedEventArgs e) => Vm.Section = "site";
    void TabAccount_Click(object? s, RoutedEventArgs e) => Vm.Section = "account";

    void OpenSite_Click(object? s, RoutedEventArgs e)
    {
        try { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(Vm.SiteUrl) { UseShellExecute = true }); }
        catch { }
    }

    void OpenInCatalog_Click(object? s, RoutedEventArgs e)
    {
        if ((s as Button)?.Tag is not PluginItem p) return;
        Vm.Category = "all"; Vm.Search = p.Name; Vm.OnlyInstalled = false; Vm.Section = "plugins";
    }

    async void ChangePw_Click(object? s, RoutedEventArgs e) => await Vm.ChangePasswordAsync();
    async void Verify_Click(object? s, RoutedEventArgs e) => await Vm.SendVerificationAsync();
    async void ResetPw_Click(object? s, RoutedEventArgs e) => await Vm.SendResetAsync();
    async void CheckUpdates_Click(object? s, RoutedEventArgs e) => await Vm.LoadAsync();

    System.Threading.Tasks.Task ShowMessage(string title, string text)
    {
        var ok = new Button { Content = "OK", Classes = { "primary" }, HorizontalAlignment = HorizontalAlignment.Right, MinWidth = 90, HorizontalContentAlignment = HorizontalAlignment.Center };
        var dlg = new Window
        {
            Title = title, Width = 460, SizeToContent = SizeToContent.Height, CanResize = false,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            Background = new SolidColorBrush(Color.Parse("#161616")),
            Icon = Icon,
            Content = new StackPanel
            {
                Margin = new Avalonia.Thickness(26), Spacing = 14,
                Children =
                {
                    new TextBlock { Text = title, FontSize = 17, FontWeight = FontWeight.SemiBold },
                    new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap, LineHeight = 20, Foreground = new SolidColorBrush(Color.Parse("#8C8C8C")) },
                    ok
                }
            }
        };
        ok.Click += (_, _) => dlg.Close();
        return dlg.ShowDialog(this);
    }
}
