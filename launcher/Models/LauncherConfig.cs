using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace AetherFork.Launcher.Models;

/// <summary>
/// Mapeia active_config.json preservando qualquer chave extra via ExtensionData,
/// garantindo compatibilidade com futuras atualizacoes dos scripts PowerShell.
/// </summary>
public class LauncherConfig
{
    [JsonPropertyName("profile_name")]
    public string ProfileName { get; set; } = "RTX 3080 10GB";

    [JsonPropertyName("description")]
    public string Description { get; set; } = "";

    [JsonPropertyName("console")]
    public string Console { get; set; } = "series-x";

    [JsonPropertyName("resolution")]
    public string Resolution { get; set; } = "2560x1440";

    [JsonPropertyName("upscaler")]
    public string Upscaler { get; set; } = "dlss";

    [JsonPropertyName("upscaler_mode")]
    public string UpscalerMode { get; set; } = "quality";

    [JsonPropertyName("dlss_preset")]
    public string DlssPreset { get; set; } = "k";

    [JsonPropertyName("sharpening")]
    public string Sharpening { get; set; } = "0.1";

    [JsonPropertyName("ray_reconstruction")]
    public string RayReconstruction { get; set; } = "off";

    [JsonPropertyName("frame_rate")]
    public int FrameRate { get; set; } = 60;

    [JsonPropertyName("frame_generation")]
    public string FrameGeneration { get; set; } = "off";

    [JsonPropertyName("frame_generator")]
    public string FrameGenerator { get; set; } = "dlss";

    [JsonPropertyName("reflex")]
    public string Reflex { get; set; } = "on";

    [JsonPropertyName("texture_detail")]
    public string TextureDetail { get; set; } = "full";

    [JsonPropertyName("stream_budget_mb")]
    public int StreamBudgetMb { get; set; } = 4200;

    [JsonPropertyName("card_budget_mb")]
    public int CardBudgetMb { get; set; } = 8800;

    [JsonPropertyName("kept_mips_mb")]
    public int KeptMipsMb { get; set; } = 512;

    [JsonPropertyName("borderless")]
    public bool Borderless { get; set; } = true;

    [JsonPropertyName("hdr")]
    public bool Hdr { get; set; } = false;

    [JsonPropertyName("first_person")]
    public bool FirstPerson { get; set; } = false;

    [JsonPropertyName("aether_menu")]
    public bool AetherMenu { get; set; } = true;

    [JsonPropertyName("mandy_edition")]
    public bool MandyEdition { get; set; } = false;

    [JsonPropertyName("aether_radio")]
    public bool AetherRadio { get; set; } = true;

    [JsonPropertyName("aether_radio_source")]
    public string AetherRadioSource { get; set; } = "spotify";

    [JsonPropertyName("aether_radio_volume")]
    public int AetherRadioVolume { get; set; } = 80;

    [JsonPropertyName("aether_wardrobe")]
    public bool AetherWardrobe { get; set; } = true;

    [JsonPropertyName("aether_swap")]
    public bool AetherSwap { get; set; } = false;

    [JsonPropertyName("homestead")]
    public bool Homestead { get; set; } = true;

    [JsonPropertyName("native_controls")]
    public bool NativeControls { get; set; } = false;

    [JsonPropertyName("aether_mp")]
    public bool AetherMp { get; set; } = false;

    [JsonPropertyName("overlay_theme")]
    public string OverlayTheme { get; set; } = "aether";

    [JsonPropertyName("perf_overlay")]
    public string PerfOverlay { get; set; } = "off";

    [JsonPropertyName("crowd_density")]
    public string CrowdDensity { get; set; } = "75%";

    [JsonPropertyName("traffic_density")]
    public string TrafficDensity { get; set; } = "75%";

    [JsonPropertyName("async_compute")]
    public bool AsyncCompute { get; set; } = false;

    [JsonPropertyName("pipeline_wait_ms")]
    public int PipelineWaitMs { get; set; } = 0;

    [JsonPropertyName("mouse_raw_thread")]
    public bool MouseRawThread { get; set; } = true;

    [JsonPropertyName("disable_ecoqos")]
    public bool DisableEcoQos { get; set; } = true;

    [JsonPropertyName("dlss_keep_sr")]
    public bool DlssKeepSr { get; set; } = false;

    [JsonPropertyName("fg_backend")]
    public string FgBackend { get; set; } = "ngx";

    [JsonPropertyName("mfg_unlocker")]
    public bool MfgUnlocker { get; set; } = false;

    [JsonPropertyName("fg_pace_made")]
    public bool FgPaceMade { get; set; } = true;

    [JsonPropertyName("fg_hudless")]
    public bool FgHudless { get; set; } = true;

    [JsonPropertyName("reflex_sleep")]
    public bool ReflexSleep { get; set; } = true;

    [JsonPropertyName("frame_warp")]
    public bool FrameWarp { get; set; } = false;

    [JsonPropertyName("frame_warp_reach")]
    public string FrameWarpReach { get; set; } = "1.9";

    [JsonPropertyName("upscaler_sharpener")]
    public string UpscalerSharpener { get; set; } = "rcas";

    [JsonPropertyName("dlss_int8")]
    public bool DlssInt8 { get; set; } = false;

    [JsonPropertyName("tearing")]
    public bool Tearing { get; set; } = true;

    [JsonPropertyName("vsync")]
    public bool Vsync { get; set; } = false;

    [JsonPropertyName("frame_catch_up")]
    public bool FrameCatchUp { get; set; } = true;

    [JsonPropertyName("flip_rebase")]
    public bool FlipRebase { get; set; } = true;

    [JsonPropertyName("vise_enabled")]
    public bool ViseEnabled { get; set; } = false;

    [JsonPropertyName("mod_bank_heist")]
    public bool ModBankHeist { get; set; } = false;

    [JsonPropertyName("mod_leonida_patrol")]
    public bool ModLeonidaPatrol { get; set; } = false;

    [JsonPropertyName("mod_flying_cars")]
    public bool ModFlyingCars { get; set; } = false;

    [JsonPropertyName("mod_extended_shops")]
    public bool ModExtendedShops { get; set; } = false;

    [JsonPropertyName("mod_garage_lens")]
    public bool ModGarageLens { get; set; } = false;

    [JsonPropertyName("mod_help_me")]
    public bool ModHelpMe { get; set; } = false;

    [JsonPropertyName("mod_fruitbridge")]
    public bool ModFruitbridge { get; set; } = false;

    [JsonExtensionData]
    public Dictionary<string, JsonElement>? ExtraFields { get; set; }

    private static readonly JsonSerializerOptions JsonOpts = new()
    {
        WriteIndented = true
    };

    public static LauncherConfig Load(string path)
    {
        if (!File.Exists(path)) return new LauncherConfig();
        var json = File.ReadAllText(path);
        return JsonSerializer.Deserialize<LauncherConfig>(json, JsonOpts) ?? new LauncherConfig();
    }

    public void Save(string path)
    {
        var json = JsonSerializer.Serialize(this, JsonOpts);
        File.WriteAllText(path, json);
    }
}
