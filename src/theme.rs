// Vymi OS monochrome theme — exact half-block V/ silhouette with bottom-to-top fill loader

pub const RESET: &str = "\x1b[0m";
pub const BOLD: &str = "\x1b[1m";
pub const DIM: &str = "\x1b[2m";

// Clean monochrome palette (#F4F4F5 -> #D4D4D8 -> #A1A1AA -> #71717A -> #3F3F46)
pub const ACCENT: &str = "\x1b[38;2;244;244;245m";  // crisp white-silver
pub const ACCENT2: &str = "\x1b[38;2;212;212;216m"; // light silver
pub const WARM: &str = "\x1b[38;2;161;161;170m";    // steel gray
pub const OK: &str = "\x1b[38;2;244;244;245m";      // bright white
pub const WARN: &str = "\x1b[38;2;212;212;216m";    // silver
pub const ERR: &str = "\x1b[38;2;161;161;170m";     // muted gray
pub const MUTED: &str = "\x1b[38;2;113;113;122m";   // graphite
pub const WHITE: &str = "\x1b[38;2;255;255;255m";   // pure white

// Raw exact silhouette converted from assets/vumios_icon.png
pub const ICON_ROWS: &[&str] = &[
    "  ██████▄           ▄██████  ▄██████",
    "   ██████▄         ▄██████  ██████▀ ",
    "    ▀██████       ▄██████  ██████▀  ",
    "     ▀██████     ▄█████▀ ▄██████▀   ",
    "      ▀██████   ██████▀ ▄██████     ",
    "        ██████▄██████▀ ▄██████      ",
    "         ███████████▀ ██████▀       ",
    "          ▀████████  ██████▀        ",
    "           ▀██████  ▄▄▄▄▄           ",
    "            ▀███▀ ▄██████▀          ",
    "              █▀ ▄██████            ",
];

// Right-wing monochrome gradient values per row (bright silver -> graphite)
pub const SLASH_SHADE: &[(u8, u8, u8)] = &[
    (244, 244, 245),
    (226, 226, 232),
    (206, 206, 214),
    (184, 184, 194),
    (160, 160, 170),
    (138, 138, 148),
    (116, 116, 126),
    (96, 96, 106),
    (78, 78, 86),
    (64, 64, 72),
    (54, 54, 60),
];

pub const LOGO: &str = concat!(
    "\n",
    "  \x1b[38;2;244;244;245m██████▄           ▄██████\x1b[38;2;244;244;245m  ▄██████\x1b[0m   \x1b[1;38;2;255;255;255mV Y M I   O S\x1b[0m\n",
    "  \x1b[38;2;244;244;245m ██████▄         ▄██████\x1b[38;2;226;226;232m  ██████▀\x1b[0m    \x1b[38;2;113;113;122misolated environment\x1b[0m\n",
    "  \x1b[38;2;244;244;245m  ▀██████       ▄██████\x1b[38;2;206;206;214m  ██████▀\x1b[0m\n",
    "  \x1b[38;2;244;244;245m   ▀██████     ▄█████▀\x1b[38;2;184;184;194m ▄██████▀\x1b[0m      \x1b[38;2;161;161;170mv0.97 · rust native\x1b[0m\n",
    "  \x1b[38;2;244;244;245m    ▀██████   ██████▀\x1b[38;2;160;160;170m ▄██████\x1b[0m\n",
    "  \x1b[38;2;244;244;245m      ██████▄██████▀\x1b[38;2;138;138;148m ▄██████\x1b[0m\n",
    "  \x1b[38;2;244;244;245m       ███████████▀\x1b[38;2;116;116;126m ██████▀\x1b[0m\n",
    "  \x1b[38;2;244;244;245m        ▀████████\x1b[38;2;96;96;106m  ██████▀\x1b[0m\n",
    "  \x1b[38;2;244;244;245m         ▀██████\x1b[38;2;78;78;86m  ▄▄▄▄▄\x1b[0m\n",
    "  \x1b[38;2;244;244;245m          ▀███▀\x1b[38;2;64;64;72m ▄██████▀\x1b[0m\n",
    "  \x1b[38;2;244;244;245m            █▀\x1b[38;2;54;54;60m ▄██████\x1b[0m\n",
);

/// Renders the V/ icon filling smoothly from bottom to top (`fill`: 0.0..=1.0),
/// with an optional diagonal shimmer sweep (`sweep`: Some(i32)) once filled.
pub fn render_fill_frame(fill: f32, sweep: Option<i32>) -> String {
    let total_rows = ICON_ROWS.len() as f32;
    let fill_line = total_rows * (1.0 - fill.clamp(0.0, 1.0));
    let mut out = String::with_capacity(4096);
    out.push_str("\x1b[H\n");

    for (y, row) in ICON_ROWS.iter().enumerate() {
        let slash_split = match y {
            0 => 25,
            1 => 24,
            2 => 23,
            3 => 22,
            4 => 21,
            5 => 20,
            6 => 19,
            7 => 17,
            8 => 16,
            9 => 15,
            _ => 14,
        };
        let (sr, sg, sb) = SLASH_SHADE[y];
        let yf = y as f32;

        for (x, ch) in row.chars().enumerate() {
            if ch == ' ' {
                out.push(' ');
                continue;
            }
            let target = if x < slash_split {
                (244i32, 244i32, 245i32)
            } else {
                (sr as i32, sg as i32, sb as i32)
            };

            let (mut r, mut g, mut b) = if yf >= fill_line {
                // Already filled region
                target
            } else if yf + 1.0 > fill_line {
                // Glowing leading wave right on the fill boundary
                (255, 255, 255)
            } else {
                // Unfilled dim graphite silhouette
                (40, 41, 48)
            };

            if let Some(sw) = sweep {
                let diag = (x as i32) + (y as i32) * 2;
                let dist = (diag - sw).abs();
                let boost = if dist <= 2 {
                    70
                } else if dist <= 4 {
                    34
                } else if dist <= 6 {
                    12
                } else {
                    0
                };
                r = (r + boost).min(255);
                g = (g + boost).min(255);
                b = (b + boost).min(255);
            }

            out.push_str(&format!("\x1b[38;2;{r};{g};{b}m{ch}"));
        }
        out.push_str(RESET);
        if y == 0 {
            out.push_str(&format!("   {BOLD}{WHITE}V Y M I   O S{RESET}"));
        } else if y == 1 {
            out.push_str(&format!("   {MUTED}isolated environment{RESET}"));
        } else if y == 3 {
            out.push_str(&format!("   {WARM}v0.97 · rust native{RESET}"));
        }
        out.push_str("\x1b[K\n");
    }
    out
}

pub fn clear_screen() {
    print!("\x1b[2J\x1b[3J\x1b[H");
}

pub fn box_line(width: usize) -> String {
    "─".repeat(width)
}

pub fn prompt(cwd_label: &str) -> String {
    format!(
        "{BOLD}{WHITE}vymi{RESET}{MUTED}@{RESET}{ACCENT2}os{RESET} {WARM}{cwd_label}{RESET} {WHITE}❯{RESET} "
    )
}
