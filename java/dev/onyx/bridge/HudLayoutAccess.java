package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.ChatScreen;
import net.minecraft.network.chat.Component;
import org.joml.Matrix3x2fStack;
import org.lwjgl.glfw.GLFW;















public final class HudLayoutAccess {
    private HudLayoutAccess() {}

    private static final long STALE_NANOS = 250_000_000L;
    public static final int SCOREBOARD = 0, BOSSBAR = 1;
    private static final int KINDS = 2;

    private static final int BAR_WIDTH = 182, BAR_HEIGHT = 5, TITLE_HEIGHT = 9;

    private static volatile long configured;

    private static final float[] offsetX = new float[KINDS], offsetY = new float[KINDS];

    private static final int[] appliedX = new int[KINDS], appliedY = new int[KINDS];

    private static final float[] minX = new float[KINDS], minY = new float[KINDS];
    private static final float[] maxX = new float[KINDS], maxY = new float[KINDS];
    private static final boolean[] pushed = new boolean[KINDS];
    private static final boolean[] wasDown = {true, true}, wasRight = {true, true};
    private static int dragging = -1;
    private static float grabX, grabY;

    private static boolean pending;


    public static void configure(float scoreboardX, float scoreboardY, float bossX, float bossY) {
        configured = System.nanoTime();

        if (dragging >= 0 || pending) return;
        offsetX[SCOREBOARD] = finite(scoreboardX) / 100f;
        offsetY[SCOREBOARD] = finite(scoreboardY) / 100f;
        offsetX[BOSSBAR] = finite(bossX) / 100f;
        offsetY[BOSSBAR] = finite(bossY) / 100f;
    }


    public static float[] poll() {
        if (!pending || dragging >= 0) return null;
        pending = false;
        return new float[] {offsetX[SCOREBOARD] * 100f, offsetY[SCOREBOARD] * 100f,
                offsetX[BOSSBAR] * 100f, offsetY[BOSSBAR] * 100f};
    }

    private static float finite(float value) {
        return Float.isFinite(value) ? Math.clamp(value, -100f, 100f) : 0f;
    }

    private static boolean live() {
        return NativeBridge.enabled && System.nanoTime() - configured <= STALE_NANOS;
    }




    public static void begin(GuiGraphicsExtractor graphics, int kind) {
        pushed[kind] = false;
        minX[kind] = minY[kind] = Float.POSITIVE_INFINITY;
        maxX[kind] = maxY[kind] = Float.NEGATIVE_INFINITY;
        if (!live()) return;
        try {
            int x = Math.round(offsetX[kind] * graphics.guiWidth());
            int y = Math.round(offsetY[kind] * graphics.guiHeight());
            appliedX[kind] = x;
            appliedY[kind] = y;
            Matrix3x2fStack pose = graphics.pose();
            pose.pushMatrix();
            pose.translate(x, y);
            pushed[kind] = true;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] HUD layout unavailable: ", error);
        }
    }


    public static void end(GuiGraphicsExtractor graphics, int kind) {
        if (!pushed[kind]) return;
        pushed[kind] = false;
        graphics.pose().popMatrix();
        try {
            drag(graphics, kind);
        } catch (Throwable error) {
            dragging = -1;
            NativeBridge.warnOnce("[onyx] HUD layout drag failed: ", error);
        }
    }


    public static void fill(GuiGraphicsExtractor graphics, int x0, int y0, int x1, int y1, int color) {
        cover(SCOREBOARD, Math.min(x0, x1), Math.min(y0, y1), Math.max(x0, x1), Math.max(y0, y1));
        graphics.fill(x0, y0, x1, y1, color);
    }


    public static void bossText(GuiGraphicsExtractor graphics, Font font, Component text, int x, int y, int color) {
        int bar = graphics.guiWidth() / 2 - BAR_WIDTH / 2;
        cover(BOSSBAR, Math.min(x, bar), y, Math.max(x + font.width(text), bar + BAR_WIDTH),
                y + TITLE_HEIGHT + BAR_HEIGHT);
        graphics.text(font, text, x, y, color);
    }

    private static void cover(int kind, float x0, float y0, float x1, float y1) {
        minX[kind] = Math.min(minX[kind], x0);
        minY[kind] = Math.min(minY[kind], y0);
        maxX[kind] = Math.max(maxX[kind], x1);
        maxY[kind] = Math.max(maxY[kind], y1);
    }



    private static void drag(GuiGraphicsExtractor graphics, int kind) {
        Minecraft mc = Minecraft.getInstance();
        boolean drawn = minX[kind] <= maxX[kind] && minY[kind] <= maxY[kind];
        boolean chat = mc.gui.screen() instanceof ChatScreen;
        if (!drawn || !chat) {
            if (dragging == kind) finish();

            wasDown[kind] = wasRight[kind] = true;
            return;
        }
        long handle = mc.getWindow().handle();
        boolean down = handle != 0 && GLFW.glfwGetMouseButton(handle, GLFW.GLFW_MOUSE_BUTTON_LEFT) == GLFW.GLFW_PRESS;
        boolean right = handle != 0 && GLFW.glfwGetMouseButton(handle, GLFW.GLFW_MOUSE_BUTTON_RIGHT) == GLFW.GLFW_PRESS;
        float mouseX = (float) mc.mouseHandler.getScaledXPos(mc.getWindow());
        float mouseY = (float) mc.mouseHandler.getScaledYPos(mc.getWindow());
        float x0 = minX[kind] + appliedX[kind], y0 = minY[kind] + appliedY[kind];
        float x1 = maxX[kind] + appliedX[kind], y1 = maxY[kind] + appliedY[kind];
        boolean over = mouseX >= x0 && mouseX < x1 && mouseY >= y0 && mouseY < y1;
        boolean pressed = down && !wasDown[kind], rightPressed = right && !wasRight[kind];
        wasDown[kind] = down;
        wasRight[kind] = right;

        float width = graphics.guiWidth(), height = graphics.guiHeight();
        if (dragging < 0 && over && rightPressed) {
            offsetX[kind] = offsetY[kind] = 0f;
            pending = true;
        } else if (dragging < 0 && over && pressed) {
            dragging = kind;
            grabX = mouseX - appliedX[kind];
            grabY = mouseY - appliedY[kind];
        }
        if (dragging == kind) {
            if (!down) {
                finish();
            } else {

                float x = keep(mouseX - grabX, -minX[kind], width - maxX[kind]);
                float y = keep(mouseY - grabY, -minY[kind], height - maxY[kind]);
                offsetX[kind] = width > 0 ? x / width : 0f;
                offsetY[kind] = height > 0 ? y / height : 0f;
            }
        }

        int alpha = dragging == kind ? 0xB0 : over ? 0x70 : 0x30;
        outline(graphics, Math.round(x0) - 1, Math.round(y0) - 1, Math.round(x1) + 1, Math.round(y1) + 1,
                alpha << 24 | 0xFFFFFF);
    }


    private static float keep(float value, float low, float high) {
        return Math.max(low, Math.min(value, Math.max(low, high)));
    }

    private static void finish() {
        dragging = -1;
        pending = true;
    }

    private static void outline(GuiGraphicsExtractor graphics, int x0, int y0, int x1, int y1, int color) {
        graphics.fill(x0, y0, x1, y0 + 1, color);
        graphics.fill(x0, y1 - 1, x1, y1, color);
        graphics.fill(x0, y0 + 1, x0 + 1, y1 - 1, color);
        graphics.fill(x1 - 1, y0 + 1, x1, y1 - 1, color);
    }
}
