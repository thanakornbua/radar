import javax.swing.*;
import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import java.util.Random;

/**
 * CDT2026 — Java port of the HC-SR04 / MG90S radar project.
 *
 * Replicates:
 *   code.ino  → Simulator inner class (servo sweep 15°-165°, distance sensing)
 *   radar.pde → Radar panel (arcs, sweep line, object marker, status bar)
 *
 * Build & run:  javac Radar.java && java Radar
 */
public class Radar extends JPanel implements Runnable {

    static final int W = 1000, H = 720;
    static final int CX = W / 2;
    static final int CY = H - (int)(H * 0.074);
    static final int MAX_DIST = 40;

    // --- Simulator (code.ino equivalent) ---
    private final int[] objects = new int[166];
    private volatile int angle = 15, dist = 200, dir = 1;

    // --- Off-screen buffer for motion-blur fade ---
    private final BufferedImage offscreen = new BufferedImage(W, H, BufferedImage.TYPE_INT_RGB);

    public Radar() {
        setPreferredSize(new Dimension(W, H));
        Random rng = new Random(42);
        for (int i = 0; i < 6; i++) {
            int a = 25 + rng.nextInt(130);
            int d =  5 + rng.nextInt(29);
            int w =  4 + rng.nextInt(13);
            for (int j = Math.max(15, a - w); j < Math.min(166, a + w); j++)
                objects[j] = d;
        }
        Thread t = new Thread(this);
        t.setDaemon(true);
        t.start();
    }

    /** Servo sweep loop — matches loop() in code.ino, 30 ms per step. */
    @Override
    public void run() {
        while (true) {
            angle += dir;
            if (angle >= 165) dir = -1;
            if (angle <= 15)  dir =  1;
            dist = (objects[angle] > 0) ? objects[angle] : 200;
            repaint();
            try { Thread.sleep(30); } catch (InterruptedException e) { return; }
        }
    }

    /** Renders one frame — mirrors draw() + helper fns in radar.pde. */
    @Override
    protected void paintComponent(Graphics g) {
        Graphics2D off = offscreen.createGraphics();
        off.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);

        // motion-blur fade (Processing: fill(0,4); rect(…))
        off.setComposite(AlphaComposite.getInstance(AlphaComposite.SRC_OVER, 4f / 255f));
        off.setColor(Color.BLACK);
        off.fillRect(0, 0, W, H - (int)(H * 0.065));
        off.setComposite(AlphaComposite.SrcOver);

        Color GREEN    = new Color(98,  245,  31);
        Color LT_GREEN = new Color(30,  250,  60);
        Color TXT_GRN  = new Color(98,  245,  60);
        Color RED_CLR  = new Color(255,  10,  10);

        // --- drawRadar() : 4 range arcs ---
        off.setColor(GREEN);
        off.setStroke(new BasicStroke(2));
        float[] factors = {1 - 0.0625f, 1 - 0.27f, 1 - 0.479f, 1 - 0.687f};
        for (float f : factors) {
            int r = (int)(W * f / 2);
            off.draw(new Arc2D.Float(CX - r, CY - r, r * 2, r * 2, 0, 180, Arc2D.OPEN));
        }

        // baseline + 5 angle spokes
        off.drawLine(0, CY, W, CY);
        for (int deg : new int[]{30, 60, 90, 120, 150}) {
            double rad = Math.toRadians(deg);
            off.drawLine(CX, CY,
                         (int)(CX + W / 2.0 * Math.cos(rad)),
                         (int)(CY - W / 2.0 * Math.sin(rad)));
        }

        // --- drawObject() : red line from detected distance to radar edge ---
        if (dist < MAX_DIST) {
            off.setColor(RED_CLR);
            off.setStroke(new BasicStroke(9, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND));
            double rad = Math.toRadians(angle);
            double pix = dist * (H - H * 0.1666) * 0.025;
            double mx  = (W - W * 0.505) / 2.0;
            off.drawLine((int)(CX + pix * Math.cos(rad)), (int)(CY - pix * Math.sin(rad)),
                         (int)(CX + mx  * Math.cos(rad)), (int)(CY - mx  * Math.sin(rad)));
        }

        // --- drawLine() : green sweep line ---
        off.setColor(LT_GREEN);
        off.setStroke(new BasicStroke(9, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND));
        double sr = Math.toRadians(angle);
        double sl = H - H * 0.12;
        off.drawLine(CX, CY,
                     (int)(CX + sl * Math.cos(sr)),
                     (int)(CY - sl * Math.sin(sr)));

        // --- drawText() : bottom status bar ---
        off.setComposite(AlphaComposite.SrcOver);
        off.setColor(Color.BLACK);
        off.fillRect(0, H - (int)(H * 0.0648), W, (int)(H * 0.0648) + 1);
        off.setColor(GREEN);
        off.setStroke(new BasicStroke(1));

        off.setFont(new Font("Arial", Font.PLAIN, 20));
        int yl = H - (int)(H * 0.0833);
        off.drawString("10cm", W - (int)(W * 0.3854), yl);
        off.drawString("20cm", W - (int)(W * 0.281),  yl);
        off.drawString("30cm", W - (int)(W * 0.177),  yl);
        off.drawString("40cm", W - (int)(W * 0.0729), yl);

        off.setFont(new Font("Arial", Font.PLAIN, 34));
        int ys    = H - (int)(H * 0.0277);
        String no = dist > MAX_DIST ? "no object" : "has object";
        off.drawString("Object: " + no,                (int)(W * 0.125), ys);
        off.drawString("Angle: " + angle + " °",  (int)(W * 0.52),  ys);
        off.drawString("Distance:",                    (int)(W * 0.74),  ys);
        if (dist < MAX_DIST)
            off.drawString(dist + " cm",               (int)(W * 0.85),  ys);

        // angle labels on radar face
        off.setColor(TXT_GRN);
        off.setFont(new Font("Arial", Font.PLAIN, 20));
        for (int deg : new int[]{30, 60, 90, 120, 150}) {
            double r2 = Math.toRadians(deg);
            int    rr = W / 2 - 40;
            off.drawString(deg + "°",
                           (int)(CX + rr * Math.cos(r2)) - 12,
                           (int)(CY - rr * Math.sin(r2)) +  5);
        }

        off.dispose();
        g.drawImage(offscreen, 0, 0, null);
    }

    public static void main(String[] args) {
        SwingUtilities.invokeLater(() -> {
            JFrame f = new JFrame("Ultrasonic Radar — CDT2026 Java");
            f.setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
            f.setResizable(false);
            f.add(new Radar());
            f.pack();
            f.setLocationRelativeTo(null);
            f.setVisible(true);
        });
    }
}
