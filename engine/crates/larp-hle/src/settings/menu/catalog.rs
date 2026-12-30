//! The rows in F10. The game definitions own the values and how they apply.
use std::borrow::Cow;

use larp_game::settings::{Choice, Page, Setting};
use crate::settings::definitions;

use crate::modules::gameinput::mnk;
use crate::modules::gameinput::remap::Set;

use super::controls::Id;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Tab {
    Graphics,
    Display,
    Controls,
    KeyBindings,
    Controller,
    DualSense,
    Advanced,
}

impl Tab {
    pub(super) const ALL: [Tab; 7] = [
        Self::Graphics, Self::Display, Self::Controls, Self::KeyBindings, Self::Controller, Self::DualSense,
        Self::Advanced,
    ];

    pub(super) fn name(self) -> &'static str {
        match self {
            Self::Graphics => "Gráficos",
            Self::Display => "Tela",
            Self::Controls => "Controles",
            Self::KeyBindings => "Teclas",
            Self::Controller => "Controle",
            Self::DualSense => "DualSense",
            Self::Advanced => "Avançado",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Item {
    Option(&'static str),
    Control(Id),
    /// One of [`PAD_ACTIONS`], or [`RESET_BUTTONS`].
    Pad(u8),
}

pub(super) struct Group {
    pub title: &'static str,
    pub note: Option<&'static str>,
    pub major: bool,
    pub items: &'static [Item],
}

const fn group(title: &'static str, items: &'static [Item]) -> Group {
    Group { title, items, note: None, major: false }
}

/// What the DualSense tab says at its top while no PlayStation controller is
/// connected.
pub(super) const FOR_PLAYSTATION: &str = "Para controles PlayStation.";

/// What only PlayStation controllers have. The text of what a PS4 controller
/// can use too says so; the rest needs a DualSense.
const PLAYSTATION: &[Group] = &[
    group("Controle", &[
        Item::Option("controller_connection"), Item::Option("controller_vibration_strength"),
        Item::Option("controller_haptics_boost"),
        Item::Option("controller_trigger_strength"), Item::Option("controller_trigger_aim"),
        Item::Option("controller_trigger_shoot"), Item::Option("controller_trigger_brake"),
        Item::Option("controller_trigger_gas"), Item::Option("controller_trigger_stiffness"),
    ]),
    group("Som e luz", &[
        Item::Option("controller_speaker"), Item::Option("controller_speaker_volume"),
        Item::Option("controller_mute_button"), Item::Option("controller_speaker_phone"),
        Item::Option("controller_cop_scanner"), Item::Option("controller_light_bar"),
        Item::Option("controller_light_bar_color"), Item::Option("controller_light_bar_jason"),
        Item::Option("controller_light_bar_lucia"), Item::Option("controller_wanted_stars"),
    ]),
    group("Touchpad", &[
        Item::Option("controller_touchpad"), Item::Option("controller_touchpad_sensitivity"),
        Item::Option("controller_touchpad_invert"), Item::Option("controller_swipe_up"),
        Item::Option("controller_swipe_up_hold"), Item::Option("controller_swipe_down"),
        Item::Option("controller_swipe_down_hold"), Item::Option("controller_swipe_left"),
        Item::Option("controller_swipe_left_hold"), Item::Option("controller_swipe_right"),
        Item::Option("controller_swipe_right_hold"),
    ]),
];

/// Whether a setting can do something in this run. One whose controller is not
/// connected still shows.
pub(super) fn usable(key: &str) -> bool {
    match key {
        // Not with the adaptive triggers turned off in the launcher.
        "controller_trigger_aim" | "controller_trigger_shoot" | "controller_trigger_brake" | "controller_trigger_gas"
        | "controller_trigger_stiffness" => cfg!(test) || crate::modules::gameinput::adaptive_triggers_available(),
        _ => true,
    }
}

/// One trigger's own strength, which is Trigger strength's until it is set.
pub(super) fn follows_trigger_strength(def: &Setting) -> bool {
    def.target.layer_default() == Some("match trigger strength")
}

/// "light bar color" as "Light bar color".
pub(super) fn capital(text: &str) -> String {
    let mut chars = text.chars();
    chars.next().map_or_else(String::new, |c| c.to_uppercase().chain(chars).collect())
}

pub(super) fn groups(tab: Tab) -> &'static [Group] {
    match tab {
        Tab::Graphics => &[IMAGE, SMOOTHNESS, DETAIL, EFFECTS, EXPERIMENTAL],
        Tab::Display => &[SCREEN, BRIGHTNESS, CAMERA, OVERLAYS],
        Tab::Controls => CONTROLS,
        Tab::KeyBindings => BINDINGS,
        Tab::Controller => BUTTONS,
        Tab::DualSense => PLAYSTATION,
        Tab::Advanced => &[RENDERING, OVERRIDES, SHADOWS, LIGHTING, WATER, TEXTURES, WORLD],
    }
}

const OVERRIDES: Group = Group {
    title: "Substituições do motor",
    note: Some("Ajustes do console nunca testados no PC. Alguns não fazem nada e outros podem afetar a imagem."),
    major: true,
    items: &[],
};

const CONTROLS: &[Group] = &[
    group("Mouse", &[
        Item::Control(Id::AimSensitivity),
        Item::Control(Id::StickSensitivity),
        Item::Control(Id::InvertY),
        Item::Control(Id::WheelWeaponSwitch),
    ]),
    group("Teclado", &[
        Item::Control(Id::SprintMode),
        Item::Control(Id::NativeActions),
        Item::Control(Id::AutoPadLayout),
        Item::Control(Id::PromptStyle),
    ]),
    group("Direção", &[
        Item::Control(Id::KeyboardDriving),
        Item::Control(Id::VehicleAutoCenter),
        Item::Control(Id::GasRamp),
    ]),
    group("Aeronaves", &[Item::Control(Id::AircraftBumperYaw), Item::Control(Id::AircraftTenkeyless)]),
    CONTROLLER,
];

// Resolve names at compile time so rearranging mnk::CONTROLS cannot move a binding to the wrong group.
const fn bind(key: &str) -> Item {
    let mut i = 0;
    while i < mnk::CONTROLS.len() {
        let candidate = mnk::CONTROLS[i].key.as_bytes();
        if candidate.len() == key.len() {
            let mut j = 0;
            while j < key.len() && candidate[j] == key.as_bytes()[j] {
                j += 1;
            }
            if j == key.len() {
                return Item::Control(Id::Bind(i));
            }
        }
        i += 1;
    }
    panic!("unknown binding")
}

const BINDINGS: &[Group] = &[
    group("A pé", &[
        bind("MoveUp"), bind("MoveDown"), bind("MoveLeft"), bind("MoveRight"),
        bind("A"), bind("X"), bind("LS"), bind("RS"), bind("Dive"), bind("Sprint"),
    ]),
    group("Combate", &[
        bind("RT"), bind("LT"), bind("B"), bind("LB"), bind("RB"),
        bind("QuickThrow"), bind("SwitchShoulder"), bind("Focus"),
    ]),
    group("Veículos", &[
        bind("Y"), bind("Handbrake"), bind("Horn"), bind("Nitro"), bind("Headlights"), bind("VehicleAim"),
    ]),
    group("Aeronaves", &[
        bind("AircraftYawLeft"), bind("AircraftYawRight"), bind("AircraftPitchForward"),
        bind("AircraftPitchBack"), bind("AircraftGear"), bind("AircraftRollLeft"),
        bind("AircraftRollRight"), bind("AircraftFire"),
    ]),
    group("Celular e menus", &[
        bind("DpadRight"), bind("DpadUp"), bind("View"), bind("Menu"), bind("DpadDown"), bind("DpadLeft"),
    ]),
    group("Minigames", &[
        bind("RightStickMouse"), bind("LookUp"), bind("LookDown"), bind("LookLeft"), bind("LookRight"),
    ]),
    group("Padrões", &[Item::Control(Id::ResetDefaults)]),
];

/// What works with every controller. The sticks are in the Controls tab.
///
/// Each row is an action of the game, as the Key bindings tab lists them: the
/// row shows which buttons do it now in its set (see
/// `crate::modules::gameinput::remap::Set`) and binds another (see
/// `change::bind_button`). Swimming is on foot: the game does not say when the
/// player swims.
const BUTTONS: &[Group] = &[
    group("A pé", &[Item::Pad(0), Item::Pad(1), Item::Pad(2), Item::Pad(3), Item::Pad(4), Item::Pad(5), Item::Pad(6)]),
    group("Combate", &[Item::Pad(7), Item::Pad(8), Item::Pad(9), Item::Pad(10), Item::Pad(11)]),
    group("Direção", &[
        Item::Pad(12), Item::Pad(13), Item::Pad(14), Item::Pad(15), Item::Pad(16), Item::Pad(17), Item::Pad(18),
        Item::Pad(19), Item::Pad(20), Item::Pad(21),
    ]),
    Group {
        title: "Voo",
        note: Some(FLYING),
        major: false,
        items: &[
            Item::Pad(22), Item::Pad(23), Item::Pad(24), Item::Pad(25), Item::Pad(26), Item::Pad(27), Item::Pad(28),
            Item::Pad(29),
        ],
    },
    Group {
        title: "Barcos e natação",
        note: Some(SWIMMING),
        major: false,
        items: &[
            Item::Pad(30), Item::Pad(31), Item::Pad(32), Item::Pad(33), Item::Pad(34), Item::Pad(35), Item::Pad(36),
            Item::Pad(37),
        ],
    },
    group("Celular e menus", &[Item::Pad(38), Item::Pad(39), Item::Pad(40), Item::Pad(41)]),
    group("DualSense Edge", &[
        Item::Option("controller_edge_left_paddle"), Item::Option("controller_edge_right_paddle"),
        Item::Option("controller_edge_left_fn"), Item::Option("controller_edge_right_fn"),
    ]),
    group("Padrões", &[Item::Pad(RESET_BUTTONS)]),
];

/// Under Flying.
const FLYING: &str = "Leme nos gatilhos (Controles) coloca o leme em L1/R1, tiro no Xis e roda de armas no Quadrado.";
/// Under Boats and swimming.
const SWIMMING: &str = "Natação usa os botões de A pé. Alterar aqui também altera a pé.";

/// The row that puts every action back on its own button, in every set.
pub(super) const RESET_BUTTONS: u8 = u8::MAX;

/// The words of row `at` of the Controller tab.
pub(super) fn pad_words(at: u8) -> Words {
    match PAD_ACTIONS.get(usize::from(at)) {
        Some(a) => a.words,
        None => Words {
            label: "Restaurar botões do controle",
            about: "Restaura cada ação para seu botão padrão, a pé e em todos os veículos.",
        },
    }
}

/// A row of the Controller tab: an action, the set of buttons it is done with
/// (`None`: every set alike), and the button that does it by default, in the
/// order remapping has.
#[derive(Clone, Copy, Debug)]
pub(super) struct PadAction {
    pub words: Words,
    pub set: Option<Set>,
    pub button: usize,
}

impl PadAction {
    /// The same action while "Aircraft bumper yaw" is on: L1 and R1 turn the
    /// nose and Cross fires, so those are the buttons the row is about.
    pub(super) const fn with_bumper_yaw(self) -> Self {
        let button = match (self.set, self.button) {
            (Some(Set::Fly), 2) => 4,
            (Some(Set::Fly), 1) => 5,
            (Some(Set::Fly), 5) => 0,
            (_, button) => button,
        };
        Self { button, ..self }
    }
}

/// What binding an action row does, after what the action is.
macro_rules! pad {
    ($label:literal, $set:expr, $button:literal, $about:literal) => {
        PadAction {
            words: Words {
                label: $label,
                about: concat!(
                    $about,
                    " Pressione Xis ou Enter e depois o novo botão (Esc ou 5s cancela). O antigo troca com o novo. Só em jogo."
                ),
            },
            set: $set,
            button: $button,
        }
    };
}

/// The Controller tab's actions, by their [`Item::Pad`] number.
pub(super) const PAD_ACTIONS: &[PadAction] = &[
    pad!("Correr / Confirmar", Some(Set::Foot), 0, "Correr a pé, nadar mais rápido e confirmar."),
    pad!("Pular / Escalar", Some(Set::Foot), 2, "Pular e escalar a pé."),
    pad!("Agachar", Some(Set::Foot), 8, "Agachar a pé."),
    pad!("Olhar para trás", Some(Set::Foot), 9, "Olhar para trás a pé."),
    pad!("Entrar no veículo", Some(Set::Foot), 3, "Entrar em um veículo."),
    pad!("Interagir", Some(Set::Foot), 13, "Interagir e menu de parceiro."),
    pad!("Direcional esquerdo", Some(Set::Foot), 12, "Ação contextual à esquerda a pé."),
    pad!("Atirar", Some(Set::Foot), 7, "Atirar ou atacar."),
    pad!("Mirar", Some(Set::Foot), 6, "Mirar."),
    pad!("Recarregar / Cancelar", Some(Set::Foot), 1, "Recarregar, cancelar e combate corpo a corpo."),
    pad!("Roda de armas", Some(Set::Foot), 4, "Segure para abrir a roda de armas."),
    pad!("Proteger-se (Cobertura)", Some(Set::Foot), 5, "Entrar em cobertura."),
    pad!("Acelerar", Some(Set::Drive), 7, "Acelerar no carro ou moto."),
    pad!("Frear / Ré", Some(Set::Drive), 6, "Frear ou dar ré no carro ou moto."),
    pad!("Freio de mão", Some(Set::Drive), 0, "Acionar o freio de mão."),
    pad!("Buzina", Some(Set::Drive), 8, "Tocar a buzina."),
    pad!("Atirar do veículo", Some(Set::Drive), 5, "Atirar de dentro do carro ou moto."),
    pad!("Roda de armas", Some(Set::Drive), 4, "Segure para abrir a roda de armas ao dirigir."),
    pad!("Olhar para trás", Some(Set::Drive), 9, "Olhar para trás enquanto dirige."),
    pad!("Rádio", Some(Set::Drive), 12, "Trocar estação de rádio."),
    pad!("Faróis", Some(Set::Drive), 13, "Ligar ou alternar faróis."),
    pad!("Sair do veículo", Some(Set::Drive), 3, "Sair do carro ou descer da moto."),
    pad!("Potência / Acelerar", Some(Set::Fly), 7, "Controlar potência em avião, helicóptero ou dirigível."),
    pad!("Leme esquerdo", Some(Set::Fly), 2, "Virar o nariz para a esquerda."),
    pad!("Leme direito", Some(Set::Fly), 1, "Virar o nariz para a direita."),
    pad!("Atirar", Some(Set::Fly), 5, "Disparar as armas da aeronave."),
    pad!("Trem de pouso", Some(Set::Fly), 8, "Recolher e baixar o trem de pouso."),
    pad!("Sair da aeronave", Some(Set::Fly), 3, "Sair da aeronave."),
    pad!("Subir drone", Some(Set::Drone), 7, "Subir com o drone. Drones usam botões próprios."),
    pad!("Descer drone", Some(Set::Drone), 6, "Descer com o drone. Drones usam botões próprios."),
    pad!("Acelerar", Some(Set::Boat), 7, "Acelerar o barco."),
    pad!("Frear / Ré", Some(Set::Boat), 6, "Frear o barco."),
    pad!("Pular com barco", Some(Set::Boat), 2, "Saltar com o barco."),
    pad!("Buzina", Some(Set::Boat), 8, "Buzina do barco."),
    pad!("Atirar do barco", Some(Set::Boat), 5, "Atirar de um barco."),
    pad!("Olhar para trás", Some(Set::Boat), 9, "Olhar para trás no barco."),
    pad!("Sair do barco", Some(Set::Boat), 3, "Sair do barco."),
    pad!("Nadar mais rápido", Some(Set::Foot), 0, "Nadar mais rápido. Mesmo botão de Correr / Confirmar a pé."),
    pad!("Celular", None, 10, "Abrir o celular. Cima nos menus. Em qualquer assento."),
    pad!("Navegação rápida", None, 11, "Segure para navegação rápida. Em qualquer assento."),
    pad!("Mapa", None, 15, "Abrir o mapa. Em qualquer assento."),
    pad!("Menu de pausa", None, 14, "Abrir o menu de pausa. Em qualquer assento."),
];

#[derive(Clone, Copy, Debug)]
pub(super) struct Words {
    pub label: &'static str,
    pub about: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Kind { Stepper, Switch, Slider, Fixed }

struct Entry {
    words: Words,
    kind: Kind,
    visible: fn(&dyn Fn(&str) -> f64) -> bool,
    descending: bool,
}

const fn row(label: &'static str, about: &'static str) -> Entry {
    Entry { words: Words { label, about }, kind: Kind::Stepper, visible: |_| true, descending: false }
}

impl Entry {
    const fn when(mut self, visible: fn(&dyn Fn(&str) -> f64) -> bool) -> Self {
        self.visible = visible;
        self
    }

    const fn slider(mut self) -> Self {
        self.kind = Kind::Slider;
        self
    }

    const fn reverse(mut self) -> Self {
        self.descending = true;
        self
    }
}

// Keep each key in one place, both for the ordered group and for lookup by key.
macro_rules! options {
    ($($group:ident($title:literal) { $($key:literal => $row:expr,)+ })+) => {
        $(const $group: Group = group($title, &[$(Item::Option($key)),+]);)+

        fn entry(key: &str) -> Option<Entry> {
            match key {
                $($($key => Some(const { $row }),)+)+
                _ => None,
            }
        }
    };
}

options! {
    IMAGE("Qualidade de imagem") {
        "upscaler" => row("Upscaling",
            "Reconstrói uma imagem nítida a partir de menos pixels. TAAU é o upscaler do jogo. DLSS requer GPU RTX."),
        "upscaler_mode" => row("Modo de Upscaling",
            "Modos menores renderizam menos pixels para mais FPS. Nativo renderiza na resolução total.")
            .when(|v| v("upscaler") > 0.0),
        "upscaler_sharpening" => row("Nitidez",
            "Aumente para mais definição. Valores muito altos geram halos claros nas bordas.")
            .slider().when(|v| v("upscaler") > 0.0),
        "upscaler_sharpener" => row("Filtro de nitidez",
            "RCAS e NIS funcionam com DLSS e FSR. CAS requer DLSS.")
            .when(|v| v("upscaler") > 0.0 && v("upscaler_sharpening") > 0.0),
        "ray_reconstruction" => row("Ray Reconstruction",
            "Usa DLSS para limpar ruído em reflexos e sombras com Ray Tracing. Consome mais VRAM."),
        "raw_reflections" => row("Reflexos brutos",
            "Reflexos mais nítidos e completos, principalmente na água. Custa FPS. Requer DLSS + Ray Reconstruction.")
            .when(|v| v("upscaler") == 1.0 && v("ray_reconstruction") > 0.0),
    }
    SMOOTHNESS("Fluidez e resposta") {
        "frame_generation" => row("Geração de quadros",
            "Adiciona quadros para movimento mais fluido. Requer DLSS, FSR ou XeSS."),
        "frame_generator" => row("Tipo de geração de quadros",
            "DLSS funciona em RTX 40/50. FSR e XeSS funcionam em placas NVIDIA e AMD (2x).")
            .when(|v| v("frame_generation") > 0.0),
        "reflex" => row("NVIDIA Reflex",
            "Reduz a latência de resposta aos comandos. Boost mantém o clock da GPU alto."),
        "anti_lag" => row("AMD Anti-Lag 2",
            "Reduz a latência de entrada em placas AMD. Desligado enquanto geração de quadros estiver ativa."),
        "frame_warp" => row("Reflex Frame Warp",
            "Experimental. Ajusta cada quadro para a mira mais recente. Requer GPU RTX e upscaler."),
        "frame_pacing" => row("Ritmo constante (Frame Pacing)",
            "Mantém os quadros espaçados de forma uniforme abaixo do limite de FPS."),
    }
    DETAIL("Detalhes") {
        "texture_detail" => row("Qualidade das texturas",
            "Reduza primeiro se faltar VRAM. Cada nível reduz pela metade a resolução das texturas em streaming.")
            .reverse(),
        "texture_sharpness" => row("Nitidez das texturas",
            "Nítida mantém detalhes finos no upscaling. Suave reduz cintilação em grades/tecidos. Aplica ao reiniciar.")
            .reverse(),
        "anisotropic_filtering" => row("Filtragem anisotrópica 16x",
            "Mantém ruas, pisos e paredes nítidos em ângulos baixos. Aplica ao reiniciar."),
        "shadow_smoothing" => row("Suavizar sombras de postes",
            "Suaviza bordas granuladas de sombras locais com Ray Tracing. Aplica ao reiniciar."),
        "full_reflections" => row("Reflexos em detalhe total",
            "Reflexos na água e vidros ficam mais nítidos. Custa alguns FPS. Aplica ao reiniciar."),
        "draw_scale" => row("Distância de visão",
            "Alcance em que objetos e vegetação mantêm detalhes. Abaixo de 100% reduz draw calls na CPU.")
            .slider(),
        "crowd_density" => row("Densidade de pedestres", "Menos pedestres alivia a CPU em áreas movimentadas.").slider(),
        "traffic_density" => row("Densidade de tráfego",
            "Menos veículos alivia a CPU em áreas movimentadas.").slider(),
    }
    EFFECTS("Efeitos") {
        "motion_blur" => row("Desfoque de movimento", "Borra movimentos rápidos."),
        "depth_of_field" => row("Profundidade de campo", "Desfoca o que está fora de foco da câmera."),
        "color_filter" => row("Filtro de cor",
            "Reduz o tom amarelado da imagem. 0% mantém original; 100% aplica correção máxima.").slider(),
        "vignette" => row("Vinheta", "Escurece os cantos da tela."),
        "aim_vignette" => row("Vinheta ao mirar/dirigir", "Escurece os cantos ao mirar ou dirigir rápido."),
        "dark_edges" => row("Bordas escuras",
            "Escurece as bordas da imagem. Se aparecerem blocos nas bordas, ligue novamente."),
        "heat_haze" => row("Distorção de calor", "Ondulação acima de asfalto quente e motores."),
        "rain_fix" => row("Correção de chuva",
            "Restaura a chuva no modo livre."),
    }
    EXPERIMENTAL("Experimental (DLSS 5 / MFG)") {
        "neural_rendering" => row("Neural Rendering (DLSS 5 / MFG)",
            "Ativa o realce neural nativo (DLSS 5 / filtro estilo MFG). Acima de 100% aplica contraste e nitidez intensos."),
        "neural_rendering_scale" => row("Neural Rendering: resolução",
            "Valores menores reduzem o custo de GPU mantendo a resolução da tela.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_passes" => row("Neural Rendering: passadas",
            "Passadas extras reforçam definição e micro-estrutura (1x a 3x).")
            .when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_style" => row("Neural Rendering: estilo",
            "Natural mantém cores originais; Standard e Cinematic aumentam contraste, profundidade e vivacidade.")
            .when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_strength" => row("Neural Rendering: força",
            "Intensidade global (20% a 500%). Acima de 100% entrega o visual forte estilo MFG.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_detail" => row("Neural Rendering: detalhe",
            "Micro-contraste e nitidez de superfície (0% a 500%). Atualiza em tempo real.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_local_tone" => row("Neural Rendering: tom local",
            "Contraste local e profundidade entre luz e sombra (0% a 500%). Atualiza em tempo real.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_skin_detail" => row("Neural Rendering: pele",
            "Detalhamento de pele dos personagens (Auto ou 0% a 500%). Atualiza em tempo real.")
            .when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_contrast" => row("Neural Rendering: contraste",
            "Curva de contraste neural entre luz e sombra (0% a 300%). Atualiza em tempo real.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_vibrance" => row("Neural Rendering: vivacidade",
            "Saturação inteligente estilo MFG sem estourar cores (0% a 300%). Atualiza em tempo real.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_shadows" => row("Neural Rendering: realce sombras",
            "Recupera visibilidade e detalhes em áreas escuras (0% a 200%). Atualiza em tempo real.")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_clarity" => row("Neural Rendering: nitidez ampla",
            "Definição de médio alcance para vegetação, prédios e asfalto (0% a 300%).")
            .slider().when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_auto_mask" => row("Neural Rendering: máscara auto",
            "Aplica máscara automática em personagens e primeiro plano (ligado por padrão).")
            .when(|v| v("neural_rendering") > 0.0),
        "neural_rendering_preset" => row("Neural Rendering: preset",
            "Variante do modelo: Auto escolhe automaticamente, A prioriza qualidade e B prioriza velocidade.")
            .when(|v| v("neural_rendering") > 0.0),
    }
    SCREEN("Tela") {
        "display_mode" => row("Modo de janela", "Alt+Enter alterna entre tela cheia sem bordas e janela."),
        "resolution" => row("Resolução",
            "Definida ao iniciar o jogo. Altere no launcher AetherFork antes de jogar."),
        "frame_rate" => row("Limite de FPS",
            "Um limite estável pode parecer mais fluido do que FPS oscilando."),
    }
    BRIGHTNESS("Brilho e HDR") {
        "gamma" => row("Gama", "Valores maiores deixam a imagem mais escura.").slider().when(|v| v("hdr") == 0.0),
        "hdr" => row("HDR", "Ative o HDR nas configurações de tela do Windows primeiro."),
        "hdr_peak_brightness" => row("Brilho máximo (nits)",
            "Ajuste para o brilho máximo do seu monitor.")
            .slider().when(|v| v("hdr") > 0.0),
        "hdr_brightness" => row("Brilho da imagem", "Brilho geral em HDR.").slider().when(|v| v("hdr") > 0.0),
        "hdr_black_level" => row("Nível de preto", "Reduza para pretos mais profundos.")
            .slider().when(|v| v("hdr") > 0.0),
        "hdr_paper_white" => row("Brilho da interface", "Brilho do HUD, menus e overlays.")
            .slider().when(|v| v("hdr") > 0.0),
    }
    CAMERA("Câmera") {
        "first_person" => row("Visão em primeira pessoa",
            "Mostra a visão do personagem em todo lugar, ou apenas dentro de veículos. Requer versão 1.0.2.1."),
        "first_person_fov" => row("Campo de visão (1ª pessoa)",
            "Largura do campo de visão em 16:9. O zoom continua funcionando.")
            .slider().when(|v| v("first_person") > 0.0),
    }
    OVERLAYS("Overlays") {
        "menu_key" => row("Tecla do menu de ajustes", "Abre ou fecha os ajustes. Padrão: F10."),
        "first_person_key" => row("Tecla de 1ª pessoa", "Escolha Desligado para liberar F7 para outra ação."),
        "perf_overlay" => row("Painel de desempenho (F9)",
            "Mostra um contador compacto de FPS ou estatísticas detalhadas."),
        "panel_scale" => row("Tamanho do painel de FPS",
            "Tamanho do painel de desempenho. Tamanhos grandes ajustam à tela.").slider(),
        "panel_key" => row("Tecla do painel de FPS",
            "Alterna o painel entre Desligado, Simples e Completo."),
        "panel_position" => row("Posição do painel de FPS",
            "Escolha onde exibir o painel de desempenho na tela."),
        "menu_scale" => row("Tamanho do menu de ajustes",
            "Redimensiona o menu e os textos mantendo centralizado.").slider(),
        "overlay_opacity" => row("Opacidade do overlay",
            "Valores menores deixam o jogo mais visível atrás dos painéis.").slider(),
        "perf_alerts" => row("Alertas de desempenho",
            "Auto avisa quando VRAM, memória ou shaders reduzem seu FPS."),
    }
    CONTROLLER("Controle") {
        "left_stick_sensitivity" => row("Sensibilidade do analógico esq.",
            "Abaixo de 100% reduz a velocidade máxima de movimento e direção.").slider(),
        "left_stick_curve" => row("Curva do analógico esq.", "Quadrática oferece controle mais fino no centro."),
        "right_stick_sensitivity" => row("Sensibilidade do analógico dir.",
            "Abaixo de 100% reduz a velocidade máxima de rotação da câmera.").slider(),
        "right_stick_curve" => row("Curva do analógico dir.",
            "Quadrática oferece controle mais fino no centro."),
    }
    RENDERING("Renderização") {
        "scaling_mode" => row("Escala de renderização", "Resolução interna quando o upscaler é TAAU.")
            .slider().when(|v| v("upscaler") == 0.0),
        "taa" => row("Anti-aliasing temporal (TAA)",
            "Suaviza serrilhados combinando vários quadros. 0 desliga."),
        "motion_blur_limit" => row("Limite do desfoque de movimento", "Tamanho máximo do rastro de desfoque.")
            .when(|v| v("motion_blur") > 0.0),
        "motion_blur_scale" => row("Força do desfoque de movimento", "Intensidade do desfoque.")
            .when(|v| v("motion_blur") > 0.0),
        "frame_warp_reach" => row("Alcance do Frame Warp",
            "Ângulo máximo por quadro. Acima de 1.9° as bordas podem borrar.")
            .when(|v| v("frame_warp") > 0.0),
        "sync_interval" => row("Intervalo de sincronização",
            "Quantas atualizações da tela cada quadro dura quando o limite de FPS é zero."),
    }
    SHADOWS("Sombras e Ray Tracing") {
        "directional_shadow_quality" => row("Sombras do sol", "Qualidade e definição das sombras solares (árvores e prédios)."),
        "local_shadow_quality" => row("Sombras de luzes locais", "Qualidade das sombras de postes e faróis."),
        "rt_directional_shadows" => row("Sombras do sol (Ray Tracing)", "Qualidade das sombras solares com Ray Tracing."),
        "rt_local_shadows" => row("Sombras locais (Ray Tracing)", "Qualidade das sombras locais com Ray Tracing."),
        "rt_lod_light_shadows" => row("Luzes distantes (Ray Tracing)",
            "Usa Ray Tracing para sombras de luzes distantes."),
        "rt_dynamic_shadows" => row("Sombras móveis (Ray Tracing)", "Usa Ray Tracing para sombras de objetos em movimento."),
        "bvh_quality" => row("Detalhe do Ray Tracing (BVH)",
            "Qualidade das estruturas de cena usadas pelo Ray Tracing."),
        "directional_screen_space_shadow_quality" => row("Sombras solares na tela",
            "Qualidade das sombras solares calculadas em espaço de tela."),
        "world_height_shadow_quality" => row("Sombras de terreno",
            "Qualidade das sombras calculadas pela altura do terreno."),
        "shadow_alpha_shadow_quality" => row("Sombras semitransparentes", "Qualidade de sombras através de folhas e telas."),
        "shadow_alpha_tinted_shadows" => row("Sombras coloridas", "Permite que vidros e telas tinjam suas sombras."),
        "shadow_grass_shadows" => row("Sombras da grama", "Qualidade das sombras projetadas pela grama."),
        "shadow_long_shadows" => row("Sombras longas", "Permite sombras alongadas ao amanhecer/entardecer."),
        "shadow_particle_shadows" => row("Sombras de partículas", "Permite que fumaça e partículas projetem sombras."),
        "shadow_soft_shadows" => row("Sombras suaves", "Qualidade da suavização nas bordas das sombras."),
    }
    LIGHTING("Iluminação e neblina") {
        "global_illumination_quality" => row("Iluminação global (GI)", "Qualidade da luz rebatida entre superfícies."),
        "volumetrics_quality" => row("Neblina e raios de luz", "Qualidade dos efeitos volumétricos e feixes de luz."),
        "lighting_quality" => row("Iluminação", "Qualidade geral da iluminação da cena."),
        "volumetrics_lighting_quality" => row("Iluminação da neblina",
            "Qualidade da luz dentro de neblina e fumaça."),
        "volumetrics_raymarch_resolution_unclamped" => row("Resolução livre da neblina",
            "Remove o limite de resolução ao traçar luz na neblina."),
        "alpha_transmission" => row("Luz através de folhas/tecidos",
            "Qualidade da luz atravessando folhagens e superfícies finas."),
        "subsurface_scatter_quality" => row("Dispersão subsuperficial (pele)",
            "Qualidade da luz espalhada na pele e materiais orgânicos."),
        "lens_flares_screen_res_div_exponent" => row("Resolução de reflexo de lente",
            "Resolução dos flares como fração da tela.").reverse(),
        "timecycle_quality" => row("Ciclo de horário",
            "Qualidade da iluminação que varia com a hora do dia."),
    }
    WATER("Água e reflexos") {
        "water_quality" => row("Água", "Qualidade da água na cena."),
        "reflection_quality" => row("Reflexos", "Qualidade dos reflexos."),
        "mirror_quality" => row("Espelhos", "Qualidade dos reflexos em espelhos."),
        "water_lighting_quality" => row("Iluminação da água", "Qualidade da luz na superfície da água."),
        "water_reflection_res_x" => row("Largura do reflexo na água", "Largura em pixels do reflexo na água."),
        "water_reflection_res_y" => row("Altura do reflexo na água", "Altura em pixels do reflexo na água."),
        "water_reflection_ssr" => row("Reflexos SSR na água",
            "Usa o que está na tela para desenhar reflexos na água."),
        "water_simulation_quality" => row("Movimento da água", "Qualidade da simulação física da água."),
        "water_surface_wave_sim_quality" => row("Ondas de superfície", "Qualidade das ondas na superfície."),
        "water_tessellation_quality" => row("Tesselação da água",
            "Subdivisão geométrica da superfície da água."),
        "ssro_sample_count" => row("Amostras de reflexo/oclusão (SSRO)",
            "Quantidade de amostras por pixel para reflexos e oclusão de tela."),
    }
    TEXTURES("Texturas e distância") {
        "grass_lod" => row("Distância da grama", "Alcance em que a grama mantém detalhes.").slider(),
        "lod_scale" => row("Distância de objetos", "Alcance em que objetos mantêm detalhes.").slider(),
        "tex_lod_scale_global" => row("Distância de texturas", "Alcance global de nitidez das texturas.").slider(),
        "tex_lod_scale_mat_high" => row("Distância materiais altos",
            "Alcance de texturas em materiais de alto detalhe.").slider(),
        "tex_lod_scale_mat_med" => row("Distância materiais médios",
            "Alcance de texturas em materiais médios.").slider(),
        "tex_lod_scale_mat_low" => row("Distância materiais baixos",
            "Alcance de texturas em materiais simples.").slider(),
        "tex_lod_scale_buildings" => row("Distância texturas de prédios",
            "Alcance de texturas em construções.").slider(),
        "tex_lod_scale_objects" => row("Distância texturas de objetos",
            "Alcance de texturas em objetos.").slider(),
        "tex_lod_scale_hd" => row("Distância modelos detalhados",
            "Alcance de texturas em modelos HD.").slider(),
        "tex_lod_scale_orphan_hd" => row("Distância modelos isolados",
            "Alcance de texturas em modelos HD independentes.").slider(),
        "tex_lod_scale_lod" => row("Texturas de modelos distantes",
            "Alcance de texturas em modelos LOD.").slider(),
        "tex_lod_scale_slod1" => row("Modelos distantes nível 1",
            "Alcance de texturas no nível 1 de distância.").slider(),
        "tex_lod_scale_slod2" => row("Modelos distantes nível 2",
            "Alcance de texturas no nível 2 de distância.").slider(),
        "tex_lod_scale_slod3" => row("Modelos distantes nível 3",
            "Alcance de texturas no nível 3 de distância.").slider(),
        "tex_lod_scale_slod4" => row("Modelos distantes nível 4",
            "Alcance de texturas no nível 4 de distância.").slider(),
        "texture_quality" => row("Qualidade de texturas do motor",
            "Nível de qualidade de textura configurado no motor."),
        "texture_streaming_quality" => row("Streaming de texturas",
            "Qualidade do carregamento contínuo de texturas ao se mover."),
        "max_tex_upgrades_per_frame" => row("Upgrades de textura/quadro",
            "Quantas texturas podem subir de qualidade por quadro."),
        "manual_mip_bias" => row("Viés de nitidez (MIP Bias)",
            "Valores negativos deixam texturas mais nítidas; positivos suavizam.").reverse(),
        "decoration_resolution_shift" => row("Resolução de decorações",
            "Resolução de texturas decorativas como fração do original.").reverse(),
        "small_cull_threshold" => row("Corte de objetos pequenos",
            "Objetos menores que este limite são ocultados à distância.").reverse(),
        "imposter_quality" => row("Impostores distantes", "Qualidade das silhuetas usadas para objetos muito distantes."),
        "sharpen_intensity" => row("Nitidez extra do motor",
            "Força extra de nitidez configurada no motor.").slider(),
    }
    WORLD("Mundo, veículos e pessoas") {
        "particle_quality" => row("Partículas", "Qualidade de fumaça, faíscas e poeira."),
        "tree_quality" => row("Árvores", "Qualidade das árvores na cena."),
        "vehicle_hd_count" => row("Veículos em alta definição",
            "Quantidade máxima de veículos em alta definição simultaneamente.").slider(),
        "vehicle_lod_bias" => row("Detalhe de veículos", "Ajusta o nível de detalhe escolhido para veículos."),
        "vehicle_max_texture_quality" => row("Limite textura de veículos", "Qualidade máxima de textura em veículos."),
        "damage_models_enabled" => row("Modelos de dano", "Exibe amassados e danos em veículos e objetos."),
        "ped_max_texture_quality" => row("Limite textura de personagens", "Qualidade máxima de textura em pessoas."),
        "ped_prop_max_texture_quality" => row("Limite textura de acessórios",
            "Qualidade máxima de textura em acessórios."),
        "weapon_max_texture_quality" => row("Limite textura de armas", "Qualidade máxima de textura em armas."),
        "hair_gpu_memory_budget" => row("Memória de cabelo (GPU)", "Memória de vídeo reservada para cabelos."),
        "hair_simulation_quality" => row("Simulação de cabelo", "Qualidade do movimento dos cabelos."),
        "fur_display_quality" => row("Pelos", "Qualidade de pelos renderizados."),
        "tree_tessellation_enabled" => row("Geometria extra em árvores",
            "Subdivide superfícies de árvores para mais detalhes."),
        "tessellation" => row("Tesselação de superfície", "Subdivisão geométrica de superfícies."),
        "pom_quality" => row("Profundidade de superfície (POM)", "Efeito de relevo em texturas planas."),
        "decal_quality" => row("Decalques", "Qualidade de marcas de pneus, tiros e sujeira."),
        "deepsurface_quality" => row("Neve, lama e areia",
            "Qualidade de superfícies deformáveis."),
        "map_msaa" => row("Suavização do mapa", "Suaviza bordas no minimapa."),
        "vrs_enabled" => row("Sombreamento variável (VRS)",
            "Permite que a GPU varie a taxa de sombreamento por região."),
        "async_compute_enabled" => row("Computação assíncrona",
            "Envia cálculos para uma fila paralela da GPU."),
        "transfer_queues_enabled" => row("Filas de transferência", "Usa filas separadas para transferência de dados."),
        "desired_fps" => row("FPS desejado",
            "Meta secundária de quadros por segundo."),
        "graphics_quality_preset" => row("Preset gráfico do motor",
            "Número do preset gráfico interno do motor."),
    }
}

pub(super) fn words(key: &str) -> Words {
    if let Some(e) = entry(key) {
        return e.words;
    }
    if let Some(w) = dualsense_words(key) {
        return w;
    }
    match definitions().find(|s| s.key == key) {
        Some(s) => Words { label: s.label, about: s.about },
        None => Words { label: "", about: "" },
    }
}

fn dualsense_words(key: &str) -> Option<Words> {
    let w = |label, about| Some(Words { label, about });
    match key {
        "controller_light_bar" => w("Efeito da barra de luz", "Luzes da polícia na barra de luz. Desligue para manter a cor fixa. Funciona também no PS4."),
        "controller_light_bar_color" => w("Cor da barra de luz", "Cor da barra de luz fora de perseguições policiais. Funciona também no controle de PS4."),
        "controller_light_bar_jason" => w("Cor da barra de luz (Jason)", "Substitui a cor da barra de luz ao jogar com Jason. Luzes da polícia têm prioridade."),
        "controller_light_bar_lucia" => w("Cor da barra de luz (Lucia)", "Substitui a cor da barra de luz ao jogar com Lucia. Luzes da polícia têm prioridade."),
        "controller_wanted_stars" => w("Estrelas nos LEDs do jogador", "Somente DualSense: exibe estrelas de procurado nos LEDs de jogador (pisca com 6)."),
        "controller_speaker" => w("Alto-falante do controle", "DualSense: celular, chamadas, GPS e rádio policial no controle ou também na saída principal."),
        "controller_speaker_volume" => w("Volume do alto-falante", "DualSense: altura do som no alto-falante do controle, de 1 a 10."),
        "controller_mute_button" => w("Botão de mudo", "DualSense: alterna sons do alto-falante do controle para a saída normal. Fica aceso no mudo."),
        "controller_speaker_phone" => w("Celular e GPS no controle", "DualSense: reproduz celular, chamadas e GPS no alto-falante do controle."),
        "controller_cop_scanner" => w("Rádio policial no controle", "DualSense: reproduz o rádio policial no alto-falante do controle."),
        "controller_connection" => w("Conexão do controle", "Auto: cabo se conectado, senão Bluetooth. USB desativa som e háptico sem cabo. Vale no PS4."),
        "controller_vibration_strength" => w("Força da vibração", "DualSense: intensidade geral da vibração (1 a 10) somada à configuração do jogo."),
        "controller_haptics_boost" => w("Reforço háptico", "DualSense via USB ou Bluetooth: deixa a vibração mais forte, até o nível Xbox no Máximo."),
        "controller_trigger_strength" => w("Força dos gatilhos", "DualSense: resistência dos gatilhos adaptáveis. 10 = PS5 padrão; acima de 10 gasta mais bateria."),
        "controller_trigger_aim" => w("Gatilho de mira (L2)", "L2 a pé e como passageiro. Acima de 10 é mais forte que no PS5 e consome mais bateria."),
        "controller_trigger_shoot" => w("Gatilho de tiro (R2)", "R2 a pé e como passageiro. Acima de 10 é mais forte que no PS5 e consome mais bateria."),
        "controller_trigger_brake" => w("Gatilho de freio (L2)", "L2 dirigindo veículos. Acima de 10 é mais forte que no PS5 e consome mais bateria."),
        "controller_trigger_gas" => w("Gatilho de acelerador (R2)", "R2 dirigindo veículos. Acima de 10 é mais forte que no PS5 e consome mais bateria."),
        "controller_trigger_stiffness" => w("Rigidez contínua", "Resistência fixa nos dois gatilhos (1 a 10). Desligada em menus, mapa e no F10."),
        "controller_touchpad" => w("Touchpad", "Um dedo move o mapa e dois dão zoom. Deslizes simulam direcional fora do mapa. Vale no PS4."),
        "controller_touchpad_sensitivity" => w("Sensibilidade do touchpad", "Velocidade do touchpad no mapa (1 a 10). Valores maiores reconhecem deslizes curtos."),
        "controller_touchpad_invert" => w("Inverter mapa no touchpad", "Desligado: move conforme o dedo. Ligado: o dedo arrasta o mapa. Vale também no PS4."),
        "controller_swipe_up" => w("Deslizar para cima", "Ação acionada ao deslizar para cima no touchpad durante o jogo."),
        "controller_swipe_down" => w("Deslizar para baixo", "Ação acionada ao deslizar para baixo no touchpad durante o jogo."),
        "controller_swipe_left" => w("Deslizar para a esquerda", "Ação acionada ao deslizar para a esquerda no touchpad durante o jogo."),
        "controller_swipe_right" => w("Deslizar para a direita", "Ação acionada ao deslizar para a direita no touchpad durante o jogo."),
        "controller_swipe_up_hold" => w("Deslizar cima e segurar", "Mantém pressionado enquanto o dedo permanecer na borda após o deslize para cima."),
        "controller_swipe_down_hold" => w("Deslizar baixo e segurar", "Mantém pressionado enquanto o dedo permanecer na borda após o deslize para baixo."),
        "controller_swipe_left_hold" => w("Deslizar esquerda e segurar", "Mantém pressionado enquanto o dedo permanecer na borda após o deslize à esquerda."),
        "controller_swipe_right_hold" => w("Deslizar direita e segurar", "Mantém pressionado enquanto o dedo permanecer na borda após o deslize à direita."),
        "controller_edge_left_paddle" => w("Pedal esquerdo (Edge)", "DualSense Edge: botão extra acionado pelo pedal traseiro esquerdo."),
        "controller_edge_right_paddle" => w("Pedal direito (Edge)", "DualSense Edge: botão extra acionado pelo pedal traseiro direito."),
        "controller_edge_left_fn" => w("Botão Fn esquerdo (Edge)", "DualSense Edge: botão extra acionado pela tecla Fn esquerda."),
        "controller_edge_right_fn" => w("Botão Fn direito (Edge)", "DualSense Edge: botão extra acionado pela tecla Fn direita."),
        _ => None,
    }
}

pub(super) fn choice(key: &str, text: &'static str) -> Cow<'static, str> {
    Cow::Borrowed(match (key, text) {
        ("panel_key", "pageup") => "Page Up",
        ("controller_connection", "usb") => "USB",
        (_, "blue") => "Azul",
        (_, "red") => "Vermelho",
        (_, "amber") => "Âmbar",
        (_, "magenta") => "Magenta",
        (_, "green") => "Verde",
        (_, "purple") => "Roxo",
        (_, "white") => "Branco",
        (_, "bluetooth") => "Bluetooth",
        (_, "max") => "Máximo",
        (_, "map") => "Mapa",
        (_, "swipes") => "Deslizes",
        (_, "map and swipes") => "Mapa e deslizes",
        (_, "cross") => "Cruz",
        (_, "circle") => "Bola",
        (_, "square") => "Quadrado",
        (_, "triangle") => "Triângulo",
        (_, "d-pad up") => "Direcional cima",
        (_, "d-pad down") => "Direcional baixo",
        (_, "d-pad left") => "Direcional esquerda",
        (_, "d-pad right") => "Direcional direita",
        (_, "options") => "Opções",
        (_, "touchpad click") => "Clique do touchpad",
        (_, "controller speaker") => "Alto-falante do controle",
        ("controller_light_bar_jason" | "controller_light_bar_lucia", "light bar color") => "Cor da barra de luz",
        (key, "off") if key.starts_with("controller_") => "Desligado",
        (key, "low") if key.starts_with("controller_") => "Baixo",
        (key, "medium") if key.starts_with("controller_") => "Médio",
        (key, "high") if key.starts_with("controller_") => "Alto",
        (key, "auto") if key.starts_with("controller_") => "Auto",
        (key, _) if key.starts_with("controller_edge_") => return capital(text).into(),
        ("panel_key", "pagedown") => "Page Down",
        ("panel_key", "scrolllock") => "Scroll Lock",
        ("panel_key", "printscreen") => "Print Screen",
        ("panel_key" | "menu_key" | "first_person_key", "off") => "Desligado",
        ("panel_key" | "menu_key" | "first_person_key", name) => {
            let mut label = name.to_owned();
            label[..1].make_ascii_uppercase();
            return label.into();
        }
        ("panel_position", "top-left") => "Superior esquerdo",
        ("panel_position", "top-right") => "Superior direito",
        ("panel_position", "bottom-left") => "Inferior esquerdo",
        ("panel_position", "bottom-right") => "Inferior direito",
        ("panel_position", "top-center") => "Superior central",
        ("panel_position", "bottom-center") => "Inferior central",
        ("first_person", "on") => "Em todo lugar",
        ("first_person", "vehicles") => "Em veículos",
        ("upscaler", "off") => "TAAU",
        ("upscaler_sharpening", "1") => "1.0",
        ("texture_detail", "1 level down") => "Metade",
        ("texture_detail", "2 levels down") => "Um quarto",
        ("decoration_resolution_shift" | "lens_flares_screen_res_div_exponent", shift) => match shift {
            "0" => "Total",
            "1" => "Metade",
            "2" => "Um quarto",
            "3" => "1/8",
            "4" => "1/16",
            _ => shift,
        },
        ("controller_speaker", "on") => "Apenas controle",
        ("controller_speaker", "both") => "Controle e saída principal",
        ("resolution", _) => return text.replace('x', "×").into(),
        ("hdr_peak_brightness" | "hdr_paper_white", _) => return format!("{text} nits").into(),
        ("first_person_fov" | "frame_warp_reach", _) => return format!("{text}°").into(),
        (_, "dlss") => "DLSS",
        (_, "fsr") => "FSR",
        (_, "xess") => "XeSS",
        (_, "rcas") => "RCAS",
        (_, "cas") => "CAS",
        (_, "nis") => "NIS",
        (_, "off") => "Desligado",
        (_, "on") => "Ligado",
        (_, "boost") => "Boost",
        (_, "simple") => "Simples",
        (_, "full") => "Total",
        ("texture_sharpness", "sharp") => "Nítida",
        ("texture_sharpness", "soft") => "Suave",
        (_, "native") => "Nativo",
        (_, "ultra quality") => "Qualidade Ultra",
        (_, "quality") => "Qualidade",
        (_, "balanced") => "Equilibrado",
        (_, "performance") => "Desempenho",
        (_, "ultra performance") => "Desempenho Ultra",
        (_, "borderless") => "Sem bordas",
        (_, "windowed") => "Janela",
        ("neural_rendering_style", "natural") => "Natural",
        ("neural_rendering_style", "standard") => "Padrão",
        ("neural_rendering_style", "cinematic") => "Cinematográfico",
        (_, "linear") => "Linear",
        (_, "quadratic") => "Quadrática",
        (_, "auto") => "Auto",
        (_, "always") => "Sempre",
        (_, "low") => "Baixo",
        (_, "medium") => "Médio",
        (_, "high") => "Alto",
        (_, "ultra") => "Ultra",
        (key, _) if key.starts_with("controller_") => return capital(text).into(),
        _ => text,
    })
}

/// One of the DualSense's options, whose words are its definition's.
fn ours(def: &Setting) -> bool {
    def.page == Page::Controller
}

/// Numbers to slide along, at most one ("off") among them not one.
fn numbers(choices: &[Choice]) -> bool {
    let numbers = choices.iter().filter(|c| c.text.trim_end_matches('%').parse::<f64>().is_ok()).count();
    numbers >= 5 && numbers + 1 >= choices.len()
}

pub(super) fn kind(def: &Setting) -> Kind {
    match def.choices {
        _ if def.key == "resolution" => Kind::Fixed,
        choices if ours(def) && numbers(choices) => Kind::Slider,
        [a, b] if (a.text, b.text) == ("off", "on") => Kind::Switch,
        _ => entry(def.key).map_or(Kind::Stepper, |e| e.kind),
    }
}

pub(super) fn order(def: &Setting) -> Vec<usize> {
    let mut indices: Vec<_> = (0..def.choices.len()).collect();
    // Identifiers follow launcher order, not numeric magnitude.
    if matches!(def.key, "neural_rendering_style" | "panel_key" | "menu_key" | "first_person_key") {
        return indices;
    }
    indices.sort_unstable_by(|&a, &b| def.choices[a].value.total_cmp(&def.choices[b].value));
    if entry(def.key).is_some_and(|e| e.descending) {
        indices.reverse();
    }
    // The game encodes full resolution as zero, before all the fractions.
    if def.key == "scaling_mode" {
        indices.rotate_left(1);
    }
    indices
}

pub(super) fn relevant(key: &str, value: &dyn Fn(&str) -> f64) -> bool {
    entry(key).is_none_or(|e| (e.visible)(value))
}

#[cfg(test)]
mod tests {
    use super::*;
    use super::super::controls;

    /// Every setting and control there is.
    fn all() -> Vec<Item> {
        let mut all: Vec<_> = definitions()
            .filter(|s| (!s.at_launch() && !s.ini_only()) || s.key == "resolution")
            .filter(|s| !s.key.starts_with("controller_remap_"))
            .map(|s| Item::Option(s.key))
            .collect();
        all.extend((0..PAD_ACTIONS.len() as u8).chain([RESET_BUTTONS]).map(Item::Pad));
        all.extend([
            Id::AimSensitivity, Id::StickSensitivity, Id::InvertY, Id::SprintMode, Id::KeyboardDriving,
            Id::VehicleAutoCenter, Id::GasRamp, Id::NativeActions, Id::AircraftBumperYaw, Id::AircraftTenkeyless,
            Id::WheelWeaponSwitch, Id::AutoPadLayout,
            Id::PromptStyle, Id::ResetDefaults,
        ].map(Item::Control));
        all.extend((0..mnk::CONTROLS.len()).map(|i| Item::Control(Id::Bind(i))));
        all
    }

    #[test]
    fn every_setting_and_control_appears_once_with_short_distinct_copy() {
        let mut expected = all();
        for tab in Tab::ALL {
            let mut in_tab = std::collections::HashSet::new();
            for group in groups(tab) {
                // Look behind, say, is a row on foot and one in each vehicle.
                let mut in_group = std::collections::HashSet::new();
                for &item in group.items {
                    let at = expected.iter().position(|&i| i == item)
                        .unwrap_or_else(|| panic!("unknown or repeated row {item:?} in {tab:?}"));
                    expected.swap_remove(at);
                    let (label, about) = match item {
                        Item::Option(key) => {
                            let w = words(key);
                            (w.label, w.about)
                        }
                        Item::Control(id) => controls::words(id),
                        Item::Pad(at) => {
                            let w = pad_words(at);
                            (w.label, w.about)
                        }
                    };
                    assert!((1..=34).contains(&label.chars().count()), "{tab:?}: {label}");
                    assert!((1..=200).contains(&about.chars().count()), "{label}: {about}");
                    let first = if matches!(item, Item::Pad(_)) { in_group.insert(label) } else { in_tab.insert(label) };
                    assert!(first, "duplicate {label} in {tab:?}: {}", group.title);
                }
            }
        }
        assert!(expected.is_empty(), "missing rows: {expected:?}");
    }

    /// One of the Controller tab's: what a button presses, or a DualSense
    /// Edge's back button.
    fn buttons(def: &Setting) -> bool {
        def.key.starts_with("controller_remap_") || def.key.starts_with("controller_edge_")
    }

    /// All the DualSense's settings are in the DualSense tab, after the
    /// Controller tab, and only there.
    #[test]
    fn the_dualsense_tab_holds_the_controller_settings() {
        let at = Tab::ALL.iter().position(|&t| t == Tab::DualSense).unwrap();
        assert_eq!(Tab::ALL[at - 1], Tab::Controller);
        let items: Vec<Item> = groups(Tab::DualSense).iter().flat_map(|g| g.items).copied().collect();
        let pads: Vec<&Setting> = definitions().filter(|d| d.page == Page::Controller && !buttons(d)).collect();
        assert_eq!(pads.len(), items.len());
        for def in pads {
            assert!(items.contains(&Item::Option(def.key)), "{}", def.key);
        }
        assert_eq!(groups(Tab::DualSense).iter().map(|g| g.title).collect::<Vec<_>>(), ["Controle", "Som e luz", "Touchpad"]);
    }

    /// What a PS4 controller has too says so, and nothing else does: read from
    /// the code that uses each. It has no adaptive triggers, speaker route or
    /// haptics here.
    #[test]
    fn the_settings_a_ps4_controller_can_use_say_so() {
        for def in definitions().filter(|d| d.page == Page::Controller && !buttons(d)) {
            let there = def.key == "controller_connection"
                || ["controller_light_bar", "controller_touchpad", "controller_swipe_"].iter().any(|start| def.key.starts_with(start));
            assert_eq!(def.about.contains("PS4"), there, "{}: {}", def.key, def.about);
        }
    }

    /// The Controller tab has every action and the Edge's buttons, after the key
    /// bindings: each action once in its set, and every set has some.
    #[test]
    fn the_controller_tab_holds_every_action_and_the_edges_buttons() {
        let at = Tab::ALL.iter().position(|&t| t == Tab::Controller).unwrap();
        assert_eq!(Tab::ALL[at - 1], Tab::KeyBindings);
        let items: Vec<Item> = groups(Tab::Controller).iter().flat_map(|g| g.items).copied().collect();
        let actions: Vec<Item> = items.iter().copied().filter(|i| matches!(i, Item::Pad(at) if *at != RESET_BUTTONS)).collect();
        assert_eq!(actions, (0..PAD_ACTIONS.len() as u8).map(Item::Pad).collect::<Vec<_>>());
        assert_eq!(items.last(), Some(&Item::Pad(RESET_BUTTONS)));
        let (buttons, edge): (Vec<&Setting>, Vec<&Setting>) = definitions()
            .filter(|d| d.page == larp_game::settings::Page::Controller && buttons(d))
            .partition(|d| d.key.starts_with("controller_remap_"));
        assert_eq!(buttons.len(), 16 * Set::ALL.len());
        assert_eq!(edge.len(), 4);
        for def in edge {
            assert!(items.contains(&Item::Option(def.key)), "{}", def.key);
            assert_eq!(kind(def), Kind::Stepper, "{}", def.key);
        }
        for set in Set::ALL {
            assert!(PAD_ACTIONS.iter().any(|a| a.set == Some(set)), "{set:?}");
        }
        for (at, a) in PAD_ACTIONS.iter().enumerate() {
            assert!(a.button < 16);
            let twice = PAD_ACTIONS[..at].iter().any(|b| b.set == a.set && b.button == a.button);
            assert_eq!(twice, a.words.label == "Nadar mais rápido", "{}", a.words.label);
        }
        // "Aircraft bumper yaw" moves an aircraft's yaw and fire, nothing else.
        let moved: Vec<_> = PAD_ACTIONS.iter().map(|a| (a, a.with_bumper_yaw()))
            .filter(|(a, b)| a.button != b.button).map(|(a, b)| (a.set, a.words.label, b.button)).collect();
        let fly = Some(Set::Fly);
        assert_eq!(moved, [(fly, "Leme esquerdo", 4), (fly, "Leme direito", 5), (fly, "Atirar", 0)]);
        assert_eq!(groups(Tab::Controller).iter().map(|g| g.title).collect::<Vec<_>>(),
            ["A pé", "Combate", "Direção", "Voo", "Barcos e natação", "Celular e menus", "DualSense Edge", "Padrões"]);
        assert_eq!(choice("controller_speaker", "on"), "Apenas controle");
        assert_eq!(choice("controller_speaker", "both"), "Controle e saída principal");
        assert_eq!(choice("controller_speaker", "off"), "Desligado");
        assert_eq!(choice("controller_edge_left_fn", "d-pad up"), "Direcional cima");
        assert_eq!(choice("controller_edge_left_fn", "off"), "Desligado");
    }

    #[test]
    fn controls_match_the_actual_ranges() {
        for def in definitions() {
            if let [off, on] = def.choices && (off.text, on.text) == ("off", "on") {
                assert_eq!(kind(def), Kind::Switch, "{}", def.key);
            } else if def.choices.iter().all(|c| c.text.ends_with('%')) {
                assert_eq!(kind(def), Kind::Slider, "{}", def.key);
            }
        }
        let control = |key: &str| kind(definitions().find(|s| s.key == key).unwrap());
        assert_eq!(control("resolution"), Kind::Fixed);
        assert_eq!(control("rt_directional_shadows"), Kind::Stepper);
        assert_eq!(control("first_person_fov"), Kind::Slider);
        assert_eq!(choice("upscaler", "off"), "TAAU");
        assert_eq!(choice("hdr_paper_white", "150"), "150 nits");
        assert_eq!(choice("first_person_fov", "90"), "90°");
    }

    #[test]
    fn all_choices_are_reachable_and_right_increases_detail() {
        for def in definitions() {
            let mut indices = order(def);
            indices.sort_unstable();
            assert_eq!(indices, (0..def.choices.len()).collect::<Vec<_>>(), "{}", def.key);
        }
        let steps = |key: &str| {
            let def = definitions().find(|s| s.key == key).unwrap();
            order(def).into_iter().map(|i| choice(key, def.choices[i].text)).collect::<Vec<_>>()
        };
        assert_eq!(steps("texture_detail"), ["Um quarto", "Metade", "Total"]);
        assert_eq!(steps("texture_sharpness"), ["Desligado", "Suave", "Nítida"]);
        assert_eq!(steps("upscaler_mode"), [
            "Desempenho Ultra", "Desempenho", "Equilibrado", "Qualidade", "Qualidade Ultra", "Nativo",
        ]);
        assert_eq!(steps("neural_rendering_scale"), ["25%", "50%", "75%", "100%"]);
        assert_eq!(steps("neural_rendering_passes"), ["1x", "2x", "3x"]);
        assert_eq!(steps("neural_rendering_style"), ["Natural", "Padrão", "Cinematográfico"]);
        assert_eq!(steps("neural_rendering_strength"), ["20%", "40%", "60%", "80%", "100%", "150%", "200%", "300%", "400%", "500%"]);
        assert_eq!(steps("neural_rendering_skin_detail"), ["Auto", "0%", "25%", "50%", "75%", "100%", "150%", "200%", "300%", "500%"]);
        assert_eq!(steps("neural_rendering_auto_mask"), ["Desligado", "Ligado"]);
        assert_eq!(steps("panel_key"), [
            "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F11", "F12", "Insert",
            "Home", "End", "Page Up", "Page Down", "Pause", "Scroll Lock", "Print Screen", "Desligado",
        ]);
        assert_eq!(steps("perf_alerts"), ["Desligado", "Auto", "Sempre"]);
        assert_eq!(steps("display_mode"), ["Janela", "Sem bordas"]);
        let scales = steps("scaling_mode");
        assert_eq!(scales[0], "1/2");
        assert_eq!(scales.last().unwrap(), "1/1");
    }

    #[test]
    fn visibility_follows_effective_values() {
        for def in definitions().filter(|d| d.key.starts_with("neural_rendering_")) {
            assert!(!relevant(def.key, &|_| 0.0), "{}", def.key);
            assert!(relevant(def.key, &|key| if key == "neural_rendering" { 1.0 } else { 0.0 }), "{}", def.key);
        }
        for (key, parent, shown_when_on) in [
            ("upscaler_mode", "upscaler", true),
            ("upscaler_sharpening", "upscaler", true),
            ("scaling_mode", "upscaler", false),
            ("frame_generator", "frame_generation", true),
            ("gamma", "hdr", false),
            ("hdr_peak_brightness", "hdr", true),
            ("hdr_brightness", "hdr", true),
            ("hdr_black_level", "hdr", true),
            ("hdr_paper_white", "hdr", true),
            ("first_person_fov", "first_person", true),
            ("motion_blur_limit", "motion_blur", true),
            ("motion_blur_scale", "motion_blur", true),
            ("frame_warp_reach", "frame_warp", true),
        ] {
            for value in [0.0, 1.0] {
                let shown = relevant(key, &|read| {
                    assert_eq!(read, parent, "{key}");
                    value
                });
                assert_eq!(shown, (value > 0.0) == shown_when_on, "{key} with {parent} = {value}");
            }
        }
        // Only DLSS has Ray Reconstruction, so other cards never see it.
        for upscaler in [0.0, 1.0, 2.0, 3.0] {
            for reconstruction in [0.0, 1.0] {
                let shown = relevant("raw_reflections", &|key| match key {
                    "upscaler" => upscaler,
                    "ray_reconstruction" => reconstruction,
                    _ => panic!("unexpected dependency {key}"),
                });
                assert_eq!(shown, upscaler == 1.0 && reconstruction == 1.0);
            }
        }
        for upscaler in [0.0, 1.0, 2.0, 3.0] {
            for strength in [0.0, 0.1] {
                let shown = relevant("upscaler_sharpener", &|key| match key {
                    "upscaler" => upscaler,
                    "upscaler_sharpening" => strength,
                    _ => panic!("unexpected dependency {key}"),
                });
                assert_eq!(shown, upscaler > 0.0 && strength > 0.0);
            }
        }
    }
}
