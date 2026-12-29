using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using AetherFork.Launcher.Models;
using Microsoft.Win32;

namespace AetherFork.Launcher;

public class ProfileItem
{
    public string Name { get; set; } = "";
    public string Description { get; set; } = "";
    public string FilePath { get; set; } = "";
}

public partial class MainWindow : Window
{
    private readonly string _rootDir;
    private readonly string _activeConfigPath;
    private LauncherConfig _config = new();
    private bool _isLoadingUi = true;
    private FileSystemWatcher? _configWatcher;
    private DateTime _lastSelfWriteUtc = DateTime.MinValue;

    public MainWindow()
    {
        InitializeComponent();
        _rootDir = ResolveRootDir();
        _activeConfigPath = Path.Combine(_rootDir, "active_config.json");

        PopulateCombos();
        LoadAll();
        StartConfigWatcher();
    }

    private void StartConfigWatcher()
    {
        try
        {
            _configWatcher = new FileSystemWatcher(_rootDir, "active_config.json")
            {
                NotifyFilter = NotifyFilters.LastWrite | NotifyFilters.Size | NotifyFilters.FileName
            };
            _configWatcher.Changed += OnExternalConfigChanged;
            _configWatcher.Created += OnExternalConfigChanged;
            _configWatcher.EnableRaisingEvents = true;
        }
        catch { }
    }

    private void OnExternalConfigChanged(object sender, FileSystemEventArgs e)
    {
        if ((DateTime.UtcNow - _lastSelfWriteUtc).TotalMilliseconds < 600) return;
        System.Threading.Thread.Sleep(150);
        Dispatcher.Invoke(() =>
        {
            LoadAll();
            TxtStatusBar.Text = "Alteração externa detectada (AetherFork.cmd) — interface atualizada!";
        });
    }

    private static string ResolveRootDir()
    {
        var dir = AppContext.BaseDirectory;
        for (int i = 0; i < 6; i++)
        {
            if (Directory.Exists(Path.Combine(dir, "core")) && Directory.Exists(Path.Combine(dir, "runtime")))
                return dir;
            var parent = Directory.GetParent(dir)?.FullName;
            if (parent == null) break;
            dir = parent;
        }
        return AppContext.BaseDirectory;
    }

    private void PopulateCombos()
    {
        CmbConsole.ItemsSource = new[] { "series-s", "series-x" };
        CmbResolution.ItemsSource = new[] { "1920x1080", "2560x1440", "3440x1440", "3840x2160", "1664x936", "1280x720" };
        CmbUpscaler.ItemsSource = new[] { "dlss", "fsr", "xess", "off" };
        CmbUpscalerMode.ItemsSource = new[] { "quality", "balanced", "performance", "ultra performance", "native", "0.54", "0.62" };
        CmbDlssPreset.ItemsSource = new[] { "k", "j", "m", "l", "default" };
        CmbRayReconstruction.ItemsSource = new[] { "off", "on" };
        CmbUpscalerSharpener.ItemsSource = new[] { "rcas", "cas", "off" };
        CmbFrameGenerator.ItemsSource = new[] { "dlss", "xess", "fsr", "mvfg", "ditto" };
        CmbFrameGeneration.ItemsSource = new[] { "off", "on", "2x", "3x", "4x" };
        CmbFgBackend.ItemsSource = new[] { "ngx", "streamline" };
        CmbFrameRate.ItemsSource = new[] { 30, 40, 60, 72, 90, 120, 0 };
        CmbPerfOverlay.ItemsSource = new[] { "off", "simple", "full" };
        CmbCrowdDensity.ItemsSource = new[] { "default", "50%", "75%", "100%" };
        CmbTextureDetail.ItemsSource = new[] { "full", "1 level down", "2 levels down" };
        CmbReflex.ItemsSource = new[] { "on", "boost", "off" };
    }

    private void LoadAll()
    {
        _isLoadingUi = true;
        _config = LauncherConfig.Load(_activeConfigPath);

        TxtActiveProfileHero.Text = _config.ProfileName;
        CmbConsole.SelectedItem = _config.Console;
        CmbResolution.SelectedItem = _config.Resolution;
        CmbUpscaler.SelectedItem = _config.Upscaler;
        CmbUpscalerMode.SelectedItem = _config.UpscalerMode;
        CmbDlssPreset.SelectedItem = _config.DlssPreset;
        CmbRayReconstruction.SelectedItem = _config.RayReconstruction;
        CmbUpscalerSharpener.SelectedItem = _config.UpscalerSharpener;
        CmbFrameGenerator.SelectedItem = _config.FrameGenerator;
        CmbFrameGeneration.SelectedItem = _config.FrameGeneration;
        CmbFgBackend.SelectedItem = _config.FgBackend;
        CmbFrameRate.SelectedItem = _config.FrameRate;
        CmbPerfOverlay.SelectedItem = _config.PerfOverlay;
        CmbCrowdDensity.SelectedItem = _config.CrowdDensity;
        CmbTextureDetail.SelectedItem = _config.TextureDetail;
        CmbReflex.SelectedItem = _config.Reflex;

        TxtStreamBudget.Text = _config.StreamBudgetMb.ToString();
        TxtCardBudget.Text = _config.CardBudgetMb.ToString();
        TxtKeptMips.Text = _config.KeptMipsMb.ToString();
        TxtSharpening.Text = _config.Sharpening;

        ChkBorderless.IsChecked = _config.Borderless;
        ChkHdr.IsChecked = _config.Hdr;
        ChkTearing.IsChecked = _config.Tearing;
        ChkVsync.IsChecked = _config.Vsync;
        ChkFlipRebase.IsChecked = _config.FlipRebase;
        ChkFirstPerson.IsChecked = _config.FirstPerson;
        ChkDlssInt8.IsChecked = _config.DlssInt8;
        ChkMfgUnlocker.IsChecked = _config.MfgUnlocker;
        ChkFgPaceMade.IsChecked = _config.FgPaceMade;
        ChkReflexSleep.IsChecked = _config.ReflexSleep;
        ChkFrameWarp.IsChecked = _config.FrameWarp;
        ChkFgHudless.IsChecked = _config.FgHudless;
        ChkFrameCatchUp.IsChecked = _config.FrameCatchUp;
        ChkAsyncCompute.IsChecked = _config.AsyncCompute;
        ChkMouseRawThread.IsChecked = _config.MouseRawThread;
        ChkDisableEcoQos.IsChecked = _config.DisableEcoQos;
        ChkDlssKeepSr.IsChecked = _config.DlssKeepSr;

        ChkAetherMenu.IsChecked = _config.AetherMenu;
        ChkHomestead.IsChecked = _config.Homestead;
        ChkAetherRadio.IsChecked = _config.AetherRadio;
        ChkAetherWardrobe.IsChecked = _config.AetherWardrobe;
        ChkMandy.IsChecked = _config.MandyEdition;
        ChkAetherSwap.IsChecked = _config.AetherSwap;
        ChkNativeControls.IsChecked = _config.NativeControls;
        ChkAetherMp.IsChecked = _config.AetherMp;

        ChkViseEnabled.IsChecked = _config.ViseEnabled;
        ChkModBankHeist.IsChecked = _config.ModBankHeist;
        ChkModLeonidaPatrol.IsChecked = _config.ModLeonidaPatrol;
        ChkModFlyingCars.IsChecked = _config.ModFlyingCars;
        ChkModExtendedShops.IsChecked = _config.ModExtendedShops;
        ChkModGarageLens.IsChecked = _config.ModGarageLens;
        ChkModHelpMe.IsChecked = _config.ModHelpMe;
        ChkModFruitbridge.IsChecked = _config.ModFruitbridge;

        LoadProfiles();
        RefreshSummary();
        RefreshHardwareAndStatus();
        RefreshLogs();
        _isLoadingUi = false;
    }

    private void LoadProfiles()
    {
        var list = new List<ProfileItem>();
        var profDir = Path.Combine(_rootDir, "profiles");
        if (Directory.Exists(profDir))
        {
            foreach (var file in Directory.GetFiles(profDir, "*.json").OrderBy(f => f))
            {
                try
                {
                    using var doc = JsonDocument.Parse(File.ReadAllText(file));
                    var root = doc.RootElement;
                    list.Add(new ProfileItem
                    {
                        Name = root.TryGetProperty("profile_name", out var pn) ? pn.GetString() ?? Path.GetFileName(file) : Path.GetFileName(file),
                        Description = root.TryGetProperty("description", out var desc) ? desc.GetString() ?? "" : "",
                        FilePath = file
                    });
                }
                catch { }
            }
        }
        CmbProfiles.ItemsSource = list;
        if (list.Count > 0) CmbProfiles.SelectedIndex = 0;
        CmbProfiles.SelectionChanged += (_, _) =>
        {
            if (CmbProfiles.SelectedItem is ProfileItem item)
                TxtProfileDesc.Text = item.Description;
        };
        if (CmbProfiles.SelectedItem is ProfileItem first) TxtProfileDesc.Text = first.Description;
    }

    private void RefreshSummary()
    {
        TxtActiveProfileHero.Text = _config.ProfileName;
        TxtVideoSummary.Text = $"{_config.Console.ToUpperInvariant()} • {_config.Resolution} • {_config.Upscaler.ToUpperInvariant()} ({_config.UpscalerMode})";
        TxtStreamSummary.Text = $"Stream {_config.StreamBudgetMb} MB • VRAM {_config.CardBudgetMb} MB • FG: {_config.FrameGeneration}";
    }

    private void RefreshHardwareAndStatus()
    {
        bool hasDlssNr = File.Exists(Path.Combine(_rootDir, "runtime", "bin", "dlss", "nvngx_dlssnr.dll"));
        TxtDlssNrStatus.Text = hasDlssNr ? "✓ nvngx_dlssnr.dll (DLSS 5 / DLSSNR)" : "nvngx_dlssnr.dll ausente";
        TxtDlssNrStatus.Foreground = (System.Windows.Media.Brush)FindResource(hasDlssNr ? "BrushGreen" : "BrushPink");

        var gameDirFile = Path.Combine(_rootDir, "runtime", "game-dir.txt");
        var gameDir = File.Exists(gameDirFile) ? File.ReadAllText(gameDirFile).Trim() : "";
        TxtGameDir.Text = gameDir;
        bool hasGame = !string.IsNullOrEmpty(gameDir) && File.Exists(Path.Combine(gameDir, "game_scarlett_master.exe"));
        TxtGameStatus.Text = hasGame ? "Pronto para jogar" : "Pasta do jogo não configurada";
        TxtGameStatus.Foreground = (System.Windows.Media.Brush)FindResource(hasGame ? "BrushGreen" : "BrushPink");

        _ = System.Threading.Tasks.Task.Run(() =>
        {
            var script = $". '{Path.Combine(_rootDir, "core", "hardware_probe.ps1")}'; " +
                         $"$h = Get-AetherHardwareInfo -RootDir '{_rootDir}'; " +
                         $"Write-Output \"$($h.GpuName)|$($h.VramMb)|$($h.CpuThreads)|$($h.RamGb)\"";
            var output = RunPowerShellCapture(script);
            var parts = output.Trim().Split('|');
            if (parts.Length >= 4)
            {
                Dispatcher.Invoke(() =>
                {
                    TxtHwGpu.Text = $"{parts[0]} ({parts[1]} MB)";
                    TxtHwCpuRam.Text = $"{parts[2]} threads • {parts[3]} GB RAM";
                    TxtGpuMini.Text = $"GPU: {parts[0]}";
                });
            }
        });
    }

    private void AnySetting_Changed(object sender, RoutedEventArgs e)
    {
        if (_isLoadingUi) return;

        if (CmbConsole.SelectedItem is string c) _config.Console = c;
        if (CmbResolution.SelectedItem is string r) _config.Resolution = r;
        if (CmbUpscaler.SelectedItem is string u) _config.Upscaler = u;
        if (CmbUpscalerMode.SelectedItem is string um) _config.UpscalerMode = um;
        if (CmbDlssPreset.SelectedItem is string dp) _config.DlssPreset = dp;
        if (CmbRayReconstruction.SelectedItem is string rr) _config.RayReconstruction = rr;
        if (CmbUpscalerSharpener.SelectedItem is string us) _config.UpscalerSharpener = us;
        if (CmbFrameGenerator.SelectedItem is string fgen) _config.FrameGenerator = fgen;
        if (CmbFrameGeneration.SelectedItem is string fg) _config.FrameGeneration = fg;
        if (CmbFgBackend.SelectedItem is string fgb) _config.FgBackend = fgb;
        if (CmbFrameRate.SelectedItem is int fps) _config.FrameRate = fps;
        if (CmbPerfOverlay.SelectedItem is string po) _config.PerfOverlay = po;
        if (CmbCrowdDensity.SelectedItem is string cd)
        {
            _config.CrowdDensity = cd;
            _config.TrafficDensity = cd;
        }
        if (CmbTextureDetail.SelectedItem is string td) _config.TextureDetail = td;
        if (CmbReflex.SelectedItem is string rf) _config.Reflex = rf;

        if (int.TryParse(TxtStreamBudget.Text, out int sb)) _config.StreamBudgetMb = sb;
        if (int.TryParse(TxtCardBudget.Text, out int cb)) _config.CardBudgetMb = cb;
        if (int.TryParse(TxtKeptMips.Text, out int km)) _config.KeptMipsMb = km;
        if (!string.IsNullOrWhiteSpace(TxtSharpening.Text)) _config.Sharpening = TxtSharpening.Text.Trim();

        _config.Borderless = ChkBorderless.IsChecked == true;
        _config.Hdr = ChkHdr.IsChecked == true;
        _config.Tearing = ChkTearing.IsChecked == true;
        _config.Vsync = ChkVsync.IsChecked == true;
        _config.FlipRebase = ChkFlipRebase.IsChecked == true;
        _config.FirstPerson = ChkFirstPerson.IsChecked == true;
        _config.DlssInt8 = ChkDlssInt8.IsChecked == true;
        _config.MfgUnlocker = ChkMfgUnlocker.IsChecked == true;
        _config.FgPaceMade = ChkFgPaceMade.IsChecked == true;
        _config.ReflexSleep = ChkReflexSleep.IsChecked == true;
        _config.FrameWarp = ChkFrameWarp.IsChecked == true;
        _config.FgHudless = ChkFgHudless.IsChecked == true;
        _config.FrameCatchUp = ChkFrameCatchUp.IsChecked == true;
        _config.AsyncCompute = ChkAsyncCompute.IsChecked == true;
        _config.MouseRawThread = ChkMouseRawThread.IsChecked == true;
        _config.DisableEcoQos = ChkDisableEcoQos.IsChecked == true;
        _config.DlssKeepSr = ChkDlssKeepSr.IsChecked == true;

        _config.AetherMenu = ChkAetherMenu.IsChecked == true;
        _config.Homestead = ChkHomestead.IsChecked == true;
        _config.AetherRadio = ChkAetherRadio.IsChecked == true;
        _config.AetherWardrobe = ChkAetherWardrobe.IsChecked == true;
        _config.MandyEdition = ChkMandy.IsChecked == true;
        _config.AetherSwap = ChkAetherSwap.IsChecked == true;
        if (_config.MandyEdition && _config.AetherSwap)
        {
            _config.AetherSwap = false;
            ChkAetherSwap.IsChecked = false;
        }
        _config.NativeControls = ChkNativeControls.IsChecked == true;
        _config.AetherMp = ChkAetherMp.IsChecked == true;

        _config.ViseEnabled = ChkViseEnabled.IsChecked == true;
        _config.ModBankHeist = ChkModBankHeist.IsChecked == true;
        _config.ModLeonidaPatrol = ChkModLeonidaPatrol.IsChecked == true;
        _config.ModFlyingCars = ChkModFlyingCars.IsChecked == true;
        _config.ModExtendedShops = ChkModExtendedShops.IsChecked == true;
        _config.ModGarageLens = ChkModGarageLens.IsChecked == true;
        _config.ModHelpMe = ChkModHelpMe.IsChecked == true;
        _config.ModFruitbridge = ChkModFruitbridge.IsChecked == true;

        _lastSelfWriteUtc = DateTime.UtcNow;
        _config.Save(_activeConfigPath);
        RefreshSummary();
        TxtStatusBar.Text = "Configuração salva em active_config.json.";
    }

    private void Nav_Checked(object sender, RoutedEventArgs e)
    {
        if (PageHome == null) return;
        PageHome.Visibility = NavHome.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageVideo.Visibility = NavVideo.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageMemory.Visibility = NavMemory.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageMods.Visibility = NavMods.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageSystem.Visibility = NavSystem.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
        PageLogs.Visibility = NavLogs.IsChecked == true ? Visibility.Visible : Visibility.Collapsed;
    }

    private void BtnMinimize_Click(object sender, RoutedEventArgs e) => WindowState = WindowState.Minimized;
    private void BtnMaximize_Click(object sender, RoutedEventArgs e) =>
        WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized;
    private void BtnClose_Click(object sender, RoutedEventArgs e) => Close();

    private void BtnApplyProfile_Click(object sender, RoutedEventArgs e)
    {
        if (CmbProfiles.SelectedItem is not ProfileItem item) return;
        _lastSelfWriteUtc = DateTime.UtcNow;
        File.Copy(item.FilePath, _activeConfigPath, true);
        LoadAll();
        TxtStatusBar.Text = $"Perfil '{item.Name}' carregado com sucesso.";
    }

    private void BtnPlay_Click(object sender, RoutedEventArgs e)
    {
        TxtStatusBar.Text = "Iniciando jogo via stability_guard.ps1...";
        var cmd = $". '{Path.Combine(_rootDir, "core", "hardware_probe.ps1")}'; " +
                  $". '{Path.Combine(_rootDir, "core", "config_manager.ps1")}'; " +
                  $". '{Path.Combine(_rootDir, "core", "crash_analyzer.ps1")}'; " +
                  $". '{Path.Combine(_rootDir, "core", "stability_guard.ps1")}'; " +
                  $"$hw = Get-AetherHardwareInfo -RootDir '{_rootDir}'; " +
                  $"$cfg = Initialize-AetherActiveConfig -RootDir '{_rootDir}'; " +
                  $"$null = Start-AetherGame -RootDir '{_rootDir}' -Hw $hw -Config $cfg";
        RunPowerShellWindow(cmd);
    }

    private void BtnBrowseGame_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFolderDialog { Title = "Selecione a pasta onde está game_scarlett_master.exe" };
        if (dlg.ShowDialog() == true)
        {
            var exePath = Path.Combine(dlg.FolderName, "game_scarlett_master.exe");
            if (!File.Exists(exePath))
            {
                MessageBox.Show("Arquivo game_scarlett_master.exe não encontrado nesta pasta.", "Aviso", MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }
            Directory.CreateDirectory(Path.Combine(_rootDir, "runtime"));
            File.WriteAllText(Path.Combine(_rootDir, "runtime", "game-dir.txt"), dlg.FolderName);
            RefreshHardwareAndStatus();
            TxtStatusBar.Text = "Pasta do jogo atualizada!";
        }
    }

    private void BtnSetupSdks_Click(object sender, RoutedEventArgs e) =>
        RunPowerShellWindow($"& '{Path.Combine(_rootDir, "scripts", "setup-sdks.ps1")}'; Read-Host 'Pressione Enter para fechar'");

    private void BtnNvFix_Click(object sender, RoutedEventArgs e) =>
        RunPowerShellWindow($". '{Path.Combine(_rootDir, "core", "stability_guard.ps1")}'; $null = Invoke-AetherNvProfileFix -LarpExePath '{Path.Combine(_rootDir, "runtime", "bin", "larp.exe")}' -SizeMb 2048; Read-Host 'Pressione Enter para fechar'");

    private void BtnPreload_Click(object sender, RoutedEventArgs e) =>
        RunPowerShellWindow($". '{Path.Combine(_rootDir, "core", "hardware_probe.ps1")}'; . '{Path.Combine(_rootDir, "core", "config_manager.ps1")}'; . '{Path.Combine(_rootDir, "core", "crash_analyzer.ps1")}'; . '{Path.Combine(_rootDir, "core", "stability_guard.ps1")}'; $hw = Get-AetherHardwareInfo -RootDir '{_rootDir}'; $cfg = Initialize-AetherActiveConfig -RootDir '{_rootDir}'; $null = Start-AetherGame -RootDir '{_rootDir}' -Hw $hw -Config $cfg -PreloadOnly; Read-Host 'Preload concluido'");

    private void BtnOpenCli_Click(object sender, RoutedEventArgs e) =>
        Process.Start(new ProcessStartInfo("cmd.exe", $"/c \"{Path.Combine(_rootDir, "AetherFork.cmd")}\"") { WorkingDirectory = _rootDir, UseShellExecute = true });

    private void BtnOpenMusic_Click(object sender, RoutedEventArgs e)
    {
        var dir = Path.Combine(_rootDir, "runtime", "radio_music");
        Directory.CreateDirectory(dir);
        Process.Start("explorer.exe", dir);
    }

    private void BtnBackupSaves_Click(object sender, RoutedEventArgs e)
    {
        var outStr = RunPowerShellCapture($". '{Path.Combine(_rootDir, "core", "mods_manager.ps1")}'; $g = if (Test-Path '{Path.Combine(_rootDir, "runtime", "game-dir.txt")}') {{ (Get-Content '{Path.Combine(_rootDir, "runtime", "game-dir.txt")}' -Raw).Trim() }} else {{ '' }}; Backup-AetherSaves -RootDir '{_rootDir}' -GameDir $g");
        TxtStatusBar.Text = string.IsNullOrWhiteSpace(outStr) ? "Nenhuma pasta de save encontrada." : $"Backup salvo em: {outStr.Trim()}";
    }

    private void BtnRefreshLogs_Click(object sender, RoutedEventArgs e) => RefreshLogs();

    private void BtnRunDiag_Click(object sender, RoutedEventArgs e)
    {
        var diag = RunPowerShellCapture($". '{Path.Combine(_rootDir, "core", "crash_analyzer.ps1")}'; Invoke-AetherLogDiagnosis -RootDir '{_rootDir}' -ExitCode 0");
        TxtLogsOutput.Text = diag;
    }

    private void RefreshLogs()
    {
        var logPath = Path.Combine(_rootDir, "runtime", "logs", "play.log");
        if (!File.Exists(logPath))
        {
            TxtLogsOutput.Text = "Nenhum play.log encontrado ainda.";
            return;
        }
        var lines = File.ReadLines(logPath).TakeLast(120);
        TxtLogsOutput.Text = string.Join(Environment.NewLine, lines);
    }

    private void RunPowerShellWindow(string command)
    {
        var encoded = Convert.ToBase64String(Encoding.Unicode.GetBytes(command));
        Process.Start(new ProcessStartInfo("powershell.exe", $"-NoProfile -ExecutionPolicy Bypass -EncodedCommand {encoded}")
        {
            WorkingDirectory = _rootDir,
            UseShellExecute = true
        });
    }

    private string RunPowerShellCapture(string command)
    {
        var encoded = Convert.ToBase64String(Encoding.Unicode.GetBytes(command));
        var psi = new ProcessStartInfo("powershell.exe", $"-NoProfile -ExecutionPolicy Bypass -EncodedCommand {encoded}")
        {
            WorkingDirectory = _rootDir,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
            CreateNoWindow = true
        };
        using var p = Process.Start(psi);
        if (p == null) return "";
        var output = p.StandardOutput.ReadToEnd();
        p.WaitForExit(8000);
        return output;
    }
}
