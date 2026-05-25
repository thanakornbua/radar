//! CDT2026 — Rust port of the HC-SR04 / MG90S radar project (minifb).
//!
//! Replicates:
//!   code.ino  → `Simulator` struct  (servo sweep 15°-165°, distance sensing)
//!   radar.pde → pixel-buffer renderer (arcs, sweep line, object marker)
//!
//! Run:  cargo run --release

use minifb::{Key, Window, WindowOptions};
use std::f64::consts::PI;
use std::time::{Duration, Instant};

const W: usize = 1000;
const H: usize = 720;
const CX: i32 = (W / 2) as i32;
const CY: i32 = H as i32 - (H as f64 * 0.074) as i32;
const MAX_DIST: i32 = 40;

// RGB packed as 0x00RRGGBB (minifb format)
const GREEN:    u32 = 0x0062_F51F;
const LT_GREEN: u32 = 0x001E_FA3C;
const RED:      u32 = 0x00FF_0A0A;

// ------------------------------------------------------------------ //
// Simulator — replicates code.ino                                     //
// ------------------------------------------------------------------ //

struct Simulator {
    angle:   i32,
    dir:     i32,
    objects: [i32; 166],
}

impl Simulator {
    fn new() -> Self {
        let mut objects = [0i32; 166];
        // deterministic LCG (same objects every run)
        let mut rng = 42u64;
        let mut next = || {
            rng = rng.wrapping_mul(6_364_136_223_846_793_005)
                     .wrapping_add(1_442_695_040_888_963_407);
            ((rng >> 33) as i32).abs()
        };
        for _ in 0..6 {
            let a = 25 + next() % 130;
            let d =  5 + next() %  29;
            let w =  4 + next() %  13;
            let lo = (a - w).max(15);
            let hi = (a + w).min(165);
            for j in lo..hi {
                objects[j as usize] = d;
            }
        }
        Simulator { angle: 15, dir: 1, objects }
    }

    /// One servo step — mirrors the for-loops in loop() of code.ino.
    fn step(&mut self) -> (i32, i32) {
        self.angle += self.dir;
        if self.angle >= 165 { self.dir = -1; }
        if self.angle <= 15  { self.dir =  1; }
        let d = self.objects[self.angle as usize];
        (self.angle, if d > 0 { d } else { 200 })
    }
}

// ------------------------------------------------------------------ //
// Pixel-buffer drawing helpers                                        //
// ------------------------------------------------------------------ //

fn set_px(buf: &mut [u32], x: i32, y: i32, color: u32) {
    if x >= 0 && x < W as i32 && y >= 0 && y < H as i32 {
        buf[y as usize * W + x as usize] = color;
    }
}

/// Bresenham line with thickness.
fn draw_line(buf: &mut [u32], x1: i32, y1: i32, x2: i32, y2: i32,
             color: u32, thick: i32) {
    let (mut x, mut y) = (x1, y1);
    let dx = (x2 - x1).abs();
    let dy = (y2 - y1).abs();
    let sx = if x1 < x2 { 1 } else { -1 };
    let sy = if y1 < y2 { 1 } else { -1 };
    let mut err = dx - dy;
    let half = thick / 2;
    loop {
        for t in -half..=half {
            set_px(buf, x + t, y,     color);
            set_px(buf, x,     y + t, color);
        }
        if x == x2 && y == y2 { break; }
        let e2 = 2 * err;
        if e2 > -dy { err -= dy; x += sx; }
        if e2 <  dx { err += dx; y += sy; }
    }
}

/// Semicircle arc 0°→180° (top half, radar orientation).
fn draw_arc(buf: &mut [u32], cx: i32, cy: i32, r: i32, color: u32) {
    let steps = (r * 4).max(360);
    let (mut px, mut py) = (cx + r, cy);
    for i in 1..=steps {
        let a = PI * i as f64 / steps as f64;
        let x = (cx as f64 + r as f64 * a.cos()) as i32;
        let y = (cy as f64 - r as f64 * a.sin()) as i32;
        draw_line(buf, px, py, x, y, color, 1);
        (px, py) = (x, y);
    }
}

/// Slow fade — replicates Processing: fill(0,4); rect(0,0,width,height-…)
fn fade(buf: &mut [u32]) {
    let limit = ((H as f64 * (1.0 - 0.065)) as usize) * W;
    for px in &mut buf[..limit] {
        let r = ((*px >> 16) & 0xFF).saturating_sub(2);
        let g = ((*px >>  8) & 0xFF).saturating_sub(2);
        let b = ( *px        & 0xFF).saturating_sub(2);
        *px = (r << 16) | (g << 8) | b;
    }
}

// ------------------------------------------------------------------ //
// Main                                                                //
// ------------------------------------------------------------------ //

fn main() {
    let mut window = Window::new(
        "Ultrasonic Radar — CDT2026 Rust",
        W, H,
        WindowOptions { resize: false, ..Default::default() },
    ).expect("window creation failed");

    window.limit_update_rate(Some(Duration::from_millis(16)));

    let mut buf  = vec![0u32; W * H];
    let mut sim  = Simulator::new();
    let mut angle = 15i32;
    let mut dist  = 200i32;
    let mut last  = Instant::now();

    while window.is_open() && !window.is_key_down(Key::Escape) {

        // advance servo every 30 ms — matches Arduino delay(30)
        if last.elapsed() >= Duration::from_millis(30) {
            (angle, dist) = sim.step();
            last = Instant::now();
        }

        // --- motion-blur fade ---
        fade(&mut buf);

        // --- drawRadar(): 4 range arcs ---
        let factors = [1.0 - 0.0625, 1.0 - 0.27, 1.0 - 0.479, 1.0 - 0.687];
        for f in factors {
            draw_arc(&mut buf, CX, CY, (W as f64 * f / 2.0) as i32, GREEN);
        }

        // baseline
        draw_line(&mut buf, 0, CY, W as i32, CY, GREEN, 1);

        // 5 angle spokes
        for deg in [30i32, 60, 90, 120, 150] {
            let r = (deg as f64).to_radians();
            draw_line(&mut buf, CX, CY,
                      (CX as f64 + W as f64 / 2.0 * r.cos()) as i32,
                      (CY as f64 - W as f64 / 2.0 * r.sin()) as i32,
                      GREEN, 1);
        }

        // --- drawObject(): red line from detection point to radar edge ---
        if dist < MAX_DIST {
            let r   = (angle as f64).to_radians();
            let pix = dist as f64 * (H as f64 - H as f64 * 0.1666) * 0.025;
            let mx  = (W as f64 - W as f64 * 0.505) / 2.0;
            draw_line(&mut buf,
                      (CX as f64 + pix * r.cos()) as i32,
                      (CY as f64 - pix * r.sin()) as i32,
                      (CX as f64 + mx  * r.cos()) as i32,
                      (CY as f64 - mx  * r.sin()) as i32,
                      RED, 9);
        }

        // --- drawLine(): bright-green sweep line ---
        {
            let r  = (angle as f64).to_radians();
            let sl = H as f64 - H as f64 * 0.12;
            draw_line(&mut buf, CX, CY,
                      (CX as f64 + sl * r.cos()) as i32,
                      (CY as f64 - sl * r.sin()) as i32,
                      LT_GREEN, 9);
        }

        // clear bottom status bar
        let bot = (H as f64 * (1.0 - 0.0648)) as usize;
        for row in bot..H {
            for col in 0..W { buf[row * W + col] = 0; }
        }

        window.update_with_buffer(&buf, W, H).expect("buffer update failed");
    }
}
