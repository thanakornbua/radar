import pygame
import math
import random
import time

# --- Window / sensor config ---
WIDTH, HEIGHT = 1000, 720
MAX_DIST      = 40        # cm detection limit (matches code.ino)
SWEEP_MS      = 30        # ms per degree  (matches Arduino delay(30))

# --- Colors (from radar.pde) ---
GREEN    = (98,  245,  31)
LT_GREEN = (30,  250,  60)
TXT_GRN  = (98,  245,  60)
RED      = (255,  10,  10)
BLACK    = (0,    0,   0)

CX = WIDTH  // 2
CY = HEIGHT - int(HEIGHT * 0.074)   # radar origin


class Simulator:
    """
    Replicates code.ino:
      - servo sweeps 15°→165°→15° (forward + reverse)
      - HC-SR04 returns distance; outputs angle,distance. over serial
    Here we simulate with pre-placed objects.
    """
    def __init__(self):
        self.angle = 15
        self.dir   = 1
        self.objs  = {}
        rng = random.Random(42)
        for _ in range(6):
            a = rng.randint(25, 155)
            d = rng.randint(5, 34)
            w = rng.randint(4, 14)
            for i in range(max(15, a - w), min(166, a + w)):
                self.objs[i] = d

    def step(self):
        self.angle += self.dir
        if self.angle >= 165: self.dir = -1
        if self.angle <= 15:  self.dir =  1
        return self.angle, self.objs.get(self.angle, 200)


def draw_arc(surf, color, cx, cy, r, lw=2):
    pts = [(int(cx + r * math.cos(math.radians(d))),
            int(cy - r * math.sin(math.radians(d))))
           for d in range(0, 181)]
    if len(pts) > 1:
        pygame.draw.lines(surf, color, False, pts, lw)


def main():
    pygame.init()
    screen  = pygame.display.set_mode((WIDTH, HEIGHT))
    pygame.display.set_caption("Ultrasonic Radar — CDT2026 Python")
    clock   = pygame.time.Clock()
    font_sm = pygame.font.SysFont("Arial", 20)
    font_lg = pygame.font.SysFont("Arial", 34)
    sim     = Simulator()
    angle, dist = 15, 200
    last_ms = pygame.time.get_ticks()

    while True:
        for ev in pygame.event.get():
            if ev.type == pygame.QUIT:
                return
            if ev.type == pygame.KEYDOWN and ev.key == pygame.K_ESCAPE:
                return

        if pygame.time.get_ticks() - last_ms >= SWEEP_MS:
            angle, dist = sim.step()
            last_ms = pygame.time.get_ticks()

        # motion-blur fade (replicates Processing: fill(0,4); rect(…))
        fade = pygame.Surface((WIDTH, HEIGHT - int(HEIGHT * 0.065)))
        fade.set_alpha(4)
        fade.fill(BLACK)
        screen.blit(fade, (0, 0))

        # 4 semicircular range arcs
        for f in [1 - 0.0625, 1 - 0.27, 1 - 0.479, 1 - 0.687]:
            draw_arc(screen, GREEN, CX, CY, int(WIDTH * f / 2))

        # baseline + 5 angle spokes
        pygame.draw.line(screen, GREEN, (0, CY), (WIDTH, CY), 2)
        for deg in [30, 60, 90, 120, 150]:
            r = math.radians(deg)
            pygame.draw.line(screen, GREEN, (CX, CY),
                             (int(CX + WIDTH // 2 * math.cos(r)),
                              int(CY - WIDTH // 2 * math.sin(r))), 2)

        # red object marker
        if dist < MAX_DIST:
            r   = math.radians(angle)
            pix = dist * (HEIGHT - HEIGHT * 0.1666) * 0.025
            mx  = (WIDTH - WIDTH * 0.505) / 2
            pygame.draw.line(screen, RED,
                             (int(CX + pix * math.cos(r)), int(CY - pix * math.sin(r))),
                             (int(CX + mx  * math.cos(r)), int(CY - mx  * math.sin(r))), 9)

        # green sweep line
        r   = math.radians(angle)
        sln = HEIGHT - HEIGHT * 0.12
        pygame.draw.line(screen, LT_GREEN, (CX, CY),
                         (int(CX + sln * math.cos(r)),
                          int(CY - sln * math.sin(r))), 9)

        # bottom status bar
        pygame.draw.rect(screen, BLACK, (0, HEIGHT - int(HEIGHT * 0.0648), WIDTH, HEIGHT))
        yl = int(HEIGHT - HEIGHT * 0.0833)
        for lbl, xf in [("10cm", 0.3854), ("20cm", 0.281),
                         ("30cm", 0.177),  ("40cm", 0.0729)]:
            screen.blit(font_sm.render(lbl, True, GREEN),
                        (int(WIDTH - WIDTH * xf), yl))
        ys     = int(HEIGHT - HEIGHT * 0.0277)
        noobj  = "no object" if dist > MAX_DIST else "has object"
        screen.blit(font_lg.render(f"Object: {noobj}",         True, GREEN), (int(WIDTH * 0.125), ys))
        screen.blit(font_lg.render(f"Angle: {angle}°",    True, GREEN), (int(WIDTH * 0.52),  ys))
        screen.blit(font_lg.render("Distance:",                 True, GREEN), (int(WIDTH * 0.74),  ys))
        if dist < MAX_DIST:
            screen.blit(font_lg.render(f"{dist} cm",           True, GREEN), (int(WIDTH * 0.85),  ys))

        # angle labels on radar face
        for lbl, deg in [("30°", 30), ("60°", 60), ("90°", 90),
                         ("120°", 120), ("150°", 150)]:
            r2 = math.radians(deg)
            rr = WIDTH // 2 - 40
            screen.blit(font_sm.render(lbl, True, TXT_GRN),
                        (int(CX + rr * math.cos(r2)) - 12,
                         int(CY - rr * math.sin(r2)) - 10))

        pygame.display.flip()
        clock.tick(60)


if __name__ == "__main__":
    main()
    pygame.quit()
