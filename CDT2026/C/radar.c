/*
 * CDT2026 — C port of the HC-SR04 / MG90S radar project (SDL2).
 *
 * Replicates:
 *   code.ino  → Simulator (servo sweep 15°-165°, HC-SR04 distance)
 *   radar.pde → Graphical display (arcs, sweep line, object marker)
 *
 * Build (Linux/macOS):  gcc -O2 -o radar radar.c -lSDL2 -lm
 * Build (Windows MSYS2): gcc -O2 -o radar radar.c -lSDL2 -lm
 *
 * Dependency: SDL2  (apt install libsdl2-dev / brew install sdl2)
 */

#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W        1000
#define H        720
#define MAX_DIST 40
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const int CX = W / 2;
static const int CY = (int)(H - H * 0.074);

/* ------------------------------------------------------------------ */
/* Simulator — replicates code.ino                                     */
/* ------------------------------------------------------------------ */

static int sim_objects[166];
static int sim_angle = 15, sim_dir = 1;

static void sim_init(void) {
    /* simple deterministic LCG so the same objects appear every run */
    unsigned long rng = 42;
#define NEXT() (rng = rng * 6364136223846793005ULL + 1442695040888963407ULL, \
                (int)((rng >> 33) & 0x7FFFFFFF))

    memset(sim_objects, 0, sizeof(sim_objects));
    for (int i = 0; i < 6; i++) {
        int a = 25 + NEXT() % 130;
        int d =  5 + NEXT() %  29;
        int w =  4 + NEXT() %  13;
        int lo = a - w < 15  ? 15  : a - w;
        int hi = a + w > 165 ? 165 : a + w;
        for (int j = lo; j < hi; j++)
            sim_objects[j] = d;
    }
#undef NEXT
}

static int sim_step(int *out_dist) {
    sim_angle += sim_dir;
    if (sim_angle >= 165) sim_dir = -1;
    if (sim_angle <= 15)  sim_dir =  1;
    *out_dist = sim_objects[sim_angle] > 0 ? sim_objects[sim_angle] : 200;
    return sim_angle;
}

/* ------------------------------------------------------------------ */
/* Drawing helpers                                                     */
/* ------------------------------------------------------------------ */

static void set_color(SDL_Renderer *r, Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
    SDL_SetRenderDrawColor(r, R, G, B, A);
}

/* Bresenham thick line */
static void draw_line(SDL_Renderer *r,
                      int x1, int y1, int x2, int y2, int thick) {
    int dx = abs(x2 - x1), dy = abs(y2 - y1);
    int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
    int err = dx - dy, x = x1, y = y1;
    int half = thick / 2;
    for (;;) {
        for (int t = -half; t <= half; t++) {
            if (dy >= dx) SDL_RenderDrawPoint(r, x + t, y);
            else          SDL_RenderDrawPoint(r, x,     y + t);
        }
        if (x == x2 && y == y2) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 <  dx) { err += dx; y += sy; }
    }
}

/* Semicircle arc from 0° to 180° (top half, radar-style) */
static void draw_arc(SDL_Renderer *r, int cx, int cy, int radius) {
    int steps = radius * 4 > 360 ? radius * 4 : 360;
    int px = cx + radius, py = cy;
    for (int i = 1; i <= steps; i++) {
        double angle = M_PI * i / steps;
        int x = (int)(cx + radius * cos(angle));
        int y = (int)(cy - radius * sin(angle));
        SDL_RenderDrawLine(r, px, py, x, y);
        px = x; py = y;
    }
}

/* ------------------------------------------------------------------ */
/* Main loop                                                           */
/* ------------------------------------------------------------------ */

int main(void) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window   *win = SDL_CreateWindow(
        "Ultrasonic Radar — CDT2026 C",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        W, H, SDL_WINDOW_SHOWN);
    SDL_Renderer *ren = SDL_CreateRenderer(
        win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    sim_init();
    int angle = 15, dist = 200;
    Uint32 last_tick = SDL_GetTicks();

    int running = 1;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = 0;
            if (ev.type == SDL_KEYDOWN &&
                ev.key.keysym.sym == SDLK_ESCAPE) running = 0;
        }

        /* advance servo angle every 30 ms — matches Arduino delay(30) */
        if (SDL_GetTicks() - last_tick >= 30) {
            angle = sim_step(&dist);
            last_tick = SDL_GetTicks();
        }

        /* --- motion-blur fade (Processing: fill(0,4); rect(…)) --- */
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 4);
        SDL_Rect fade = {0, 0, W, H - (int)(H * 0.065)};
        SDL_RenderFillRect(ren, &fade);

        /* --- drawRadar(): 4 semicircular range arcs --- */
        set_color(ren, 98, 245, 31, 255);
        float factors[4] = {1-0.0625f, 1-0.27f, 1-0.479f, 1-0.687f};
        for (int i = 0; i < 4; i++)
            draw_arc(ren, CX, CY, (int)(W * factors[i] / 2));

        /* baseline + angle spokes */
        SDL_RenderDrawLine(ren, 0, CY, W, CY);
        int spokes[5] = {30, 60, 90, 120, 150};
        for (int i = 0; i < 5; i++) {
            double rad = spokes[i] * M_PI / 180.0;
            SDL_RenderDrawLine(ren, CX, CY,
                               (int)(CX + W / 2.0 * cos(rad)),
                               (int)(CY - W / 2.0 * sin(rad)));
        }

        /* --- drawObject(): red marker from detection point to edge --- */
        if (dist < MAX_DIST) {
            set_color(ren, 255, 10, 10, 255);
            double rad = angle * M_PI / 180.0;
            double pix = dist * (H - H * 0.1666) * 0.025;
            double mx  = (W - W * 0.505) / 2.0;
            draw_line(ren,
                      (int)(CX + pix * cos(rad)), (int)(CY - pix * sin(rad)),
                      (int)(CX + mx  * cos(rad)), (int)(CY - mx  * sin(rad)), 9);
        }

        /* --- drawLine(): bright-green sweep line --- */
        set_color(ren, 30, 250, 60, 255);
        {
            double rad  = angle * M_PI / 180.0;
            double slen = H - H * 0.12;
            draw_line(ren, CX, CY,
                      (int)(CX + slen * cos(rad)),
                      (int)(CY - slen * sin(rad)), 9);
        }

        /* --- clear bottom status bar --- */
        set_color(ren, 0, 0, 0, 255);
        SDL_Rect bot = {0, H - (int)(H * 0.0648), W, (int)(H * 0.0648) + 1};
        SDL_RenderFillRect(ren, &bot);

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
