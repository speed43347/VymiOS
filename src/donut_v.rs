// 3D spinning ASCII "V/" renderer in the classic donut.c style (.,-~:;=!*#$@)
use std::io::{self, Write};
use std::thread;
use std::time::Duration;

const RAMP: &[u8] = b".,-~:;=!*#$@";
const W: usize = 64;
const H: usize = 24;

// Crisp 2D glyph mask for "V/" (matches our exact V + slanted 2-segment / icon)
const GLYPH: &[&str] = &[
    "####      ####   #####",
    " ####    ####   ##### ",
    "  ####  ####   #####  ",
    "   ###  ###   #####   ",
    "   ########  #####    ",
    "    ######  #####     ",
    "     ####   ####      ",
    "      ##              ",
    "           ####       ",
    "          ####        ",
];

fn render_frame(angle_y: f32, angle_x: f32) -> String {
    let mut output = vec![b' '; W * H];
    let mut zbuf = vec![f32::NEG_INFINITY; W * H];

    let (sin_y, cos_y) = angle_y.sin_cos();
    let (sin_x, cos_x) = angle_x.sin_cos();

    let gh = GLYPH.len() as f32;
    let gw = GLYPH[0].len() as f32;

    // Light direction (normalized, top-front-right like classic donut.c)
    let lx = 0.35f32;
    let ly = -0.55f32;
    let lz = 0.75f32;

    let half_d = 1.6f32;

    // Sample 3D extruded volume of V/
    let gy_steps = (gh * 2.4) as i32;
    let gx_steps = (gw * 2.0) as i32;
    let gz_steps = 9i32;

    for iy in 0..gy_steps {
        let fy = (iy as f32) / 2.4;
        let row_i = fy as usize;
        if row_i >= GLYPH.len() {
            continue;
        }
        let row_bytes = GLYPH[row_i].as_bytes();

        for ix in 0..gx_steps {
            let fx = (ix as f32) / 2.0;
            let col_i = fx as usize;
            if col_i >= row_bytes.len() || row_bytes[col_i] == b' ' {
                continue;
            }

            let is_edge = row_i == 0
                || row_i + 1 >= GLYPH.len()
                || col_i == 0
                || col_i + 1 >= row_bytes.len()
                || row_bytes.get(col_i.wrapping_sub(1)).copied().unwrap_or(b' ') == b' '
                || row_bytes.get(col_i + 1).copied().unwrap_or(b' ') == b' '
                || GLYPH[row_i - 1].as_bytes().get(col_i).copied().unwrap_or(b' ') == b' '
                || GLYPH[row_i + 1].as_bytes().get(col_i).copied().unwrap_or(b' ') == b' ';

            for iz in 0..gz_steps {
                let is_front = iz == 0;
                let is_back = iz == gz_steps - 1;
                if !is_front && !is_back && !is_edge {
                    continue;
                }

                let px = (fx - gw * 0.5) * 1.15;
                let py = (fy - gh * 0.5) * 1.85;
                let pz = ((iz as f32) / (gz_steps - 1) as f32 * 2.0 - 1.0) * half_d;

                // Surface normal
                let (mut nx, mut ny, mut nz) = if is_front {
                    (0.0, 0.0, 1.0)
                } else if is_back {
                    (0.0, 0.0, -1.0)
                } else {
                    let dx = (col_i as f32 - gw * 0.5).signum();
                    let dy = (row_i as f32 - gh * 0.5).signum();
                    (dx * 0.8, dy * 0.4, 0.25)
                };

                // Slight bevel shading for front/back edges
                if (is_front || is_back) && is_edge {
                    nx += 0.25;
                    ny -= 0.25;
                }
                let nlen = (nx * nx + ny * ny + nz * nz).sqrt().max(0.001);
                nx /= nlen;
                ny /= nlen;
                nz /= nlen;

                // Rotate position around Y then X
                let x1 = px * cos_y + pz * sin_y;
                let z1 = -px * sin_y + pz * cos_y;
                let y2 = py * cos_x - z1 * sin_x;
                let z2 = py * sin_x + z1 * cos_x;

                // Rotate normal
                let nx1 = nx * cos_y + nz * sin_y;
                let nz1 = -nx * sin_y + nz * cos_y;
                let ny2 = ny * cos_x - nz1 * sin_x;
                let nz2 = ny * sin_x + nz1 * cos_x;

                let dist = 34.0f32;
                let ooz = 1.0 / (dist + z2);
                let sx = (W as f32 * 0.5 + 32.0 * ooz * x1) as i32;
                let sy = (H as f32 * 0.5 + 16.5 * ooz * y2) as i32;

                if sx < 0 || sx >= W as i32 || sy < 0 || sy >= H as i32 {
                    continue;
                }
                let idx = sy as usize * W + sx as usize;
                if ooz > zbuf[idx] {
                    zbuf[idx] = ooz;
                    let lum = (nx1 * lx + ny2 * ly + nz2 * lz).clamp(0.0, 1.0);
                    let shade = ((lum * (RAMP.len() - 1) as f32).round() as usize).min(RAMP.len() - 1);
                    output[idx] = RAMP[shade];
                }
            }
        }
    }

    let mut s = String::with_capacity(W * H + H * 4);
    s.push_str("\x1b[H");
    for y in 0..H {
        let start = y * W;
        s.push_str("  ");
        s.push_str(std::str::from_utf8(&output[start..start + W]).unwrap_or(""));
        s.push_str("\x1b[K\n");
    }
    s
}

pub fn play_spin(frames: usize, frame_ms: u64, show_label: bool) {
    print!("\x1b[2J\x1b[H\x1b[?25l");
    let _ = io::stdout().flush();

    let mut ay = 0.0f32;
    let mut ax = 0.18f32;
    for i in 0..frames {
        print!("{}", render_frame(ay, ax));
        if show_label {
            let pct = ((i + 1) * 100) / frames.max(1);
            print!("  \x1b[38;2;244;244;245mV Y M I   O S\x1b[0m  \x1b[38;2;113;113;122m[{pct:3}%]\x1b[0m\x1b[K");
        }
        let _ = io::stdout().flush();
        ay += 0.085;
        ax = 0.18 * (ay * 0.6).cos();
        thread::sleep(Duration::from_millis(frame_ms));
    }

    print!("\x1b[?25h\n");
    let _ = io::stdout().flush();
}
