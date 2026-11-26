import java.nio.charset.StandardCharsets;
import net.minecraft.client.renderer.state.gui.GuiRenderState;


public final class LabelSnapshotFixture {
    public static int mode;
    private static final String[] NAMES = {"wafauogf", "Player_123", "§6Игрок", "§6[NPC] Sword", "Zombie"};
    private static final String[] DISPLAY = {"§8[NPC] §6wafauogf", "§8[VIP] §6★ Player_123 §7✦",
                                            "§6Игрок§r", "§6[NPC] Sword", "Zombie"};
    public static Object[] snapshot(double range, int initialCapacity, boolean sight) {
        if (mode == -1) return null;
        if (mode >= 128) {

            double[] data = new double[17 + 32 * mode];
            String[] names = new String[mode], display = new String[mode];
            data[0] = mode;
            for (int i : new int[]{0, 5, 10, 15}) data[1 + i] = 1;
            for (int i = 0; i < mode; ++i) {
                int base = 17 + 32 * i;
                java.util.Arrays.fill(data, base + 7, base + 32, -1);
                data[base + 3] = .6;
                data[base + 4] = 1.8;
                data[base + 5] = 8;
                data[base + 6] = i == 0 ? 3 : 4;
                data[base + 31] = i + 1;
                names[i] = i == 0 ? "wafauogf" : "Item_" + i;
                display[i] = i == 0 ? "[NPC] wafauogf" : names[i];
            }
            int last = mode - 1, base = 17 + 32 * last;
            data[base + 6] = 2 | 8 | 32;
            data[base + 7] = 15;
            data[base + 8] = 20;
            data[base + 10 + 4 * 3] = 7;
            names[last] = "Zombie";
            display[last] = "§2Zombie";
            return new Object[]{data, names, display};
        }
        double[] data = new double[17 + 32 * NAMES.length];
        data[0] = NAMES.length;
        for (int i : new int[]{0, 5, 10, 15}) data[1 + i] = 1;
        for (int i = 0; i < NAMES.length; ++i) {
            int base = 17 + 32 * i;
            data[base + 3] = .6;
            data[base + 4] = 1.8;
            data[base + 5] = 8;
            data[base + 6] = i == 4 ? 2 | 8 | 32 : i == 3 ? 4 : 3;
            data[base + 7] = 15;
            data[base + 8] = 20;
            data[base + 31] = i + 1;
        }
        return new Object[]{data, NAMES, DISPLAY};
    }
    public static Object[] targetSnapshot(Object ignored) {
        if (mode < 0) return null;
        return new Object[]{new double[]{mode + 1, 15, 20, 0, 0, 1, 0, 1, 2, 18, 20, 0, 0.625, 0.375, 0.75, 0.625, 0.5},
            NAMES[mode].getBytes(StandardCharsets.UTF_8), new long[]{100 + mode},
            "test:skin".getBytes(StandardCharsets.UTF_8), DISPLAY[mode].getBytes(StandardCharsets.UTF_8)};
    }
    public static long targetTexture(String key) { return 101; }
    public static Object[] effectsSnapshot() {return null;}
    public static Object[] infoSnapshot() {return null;}
    public static int combatState(int id) { return mode < 0 ? 0 : 1; }
    public static double[] frame(boolean visible, boolean home) { return null; }
    public static int[] drainEvents() { return new int[0]; }
    public static void requestClose() {}
    public static void homeAction(int action) {}
    public static void icons(GuiRenderState state, int[] entities, int[] slots, float[] rects) {}
    public static int blockItem(String path) {return -1;}
    public static String item(int id) { return id == 7 ? "iron_sword" : null; }
    public static String potion(int id) { return null; }
    public static double[] sprite(String name) { return null; }
    public static double[] itemSprite(int id) {
        return id == 7 ? new double[]{0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0} : null;
    }
    public static long[] atlas() { return new long[]{mode >= 128 ? 90 : 0, 0}; }
}
