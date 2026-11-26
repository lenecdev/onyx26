package dev.onyx.bridge;

import com.mojang.blaze3d.pipeline.RenderPipeline;
import com.mojang.blaze3d.vertex.VertexConsumer;
import java.lang.reflect.Field;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Set;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.ChatScreen;
import net.minecraft.client.gui.screens.PauseScreen;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.gui.screens.inventory.AbstractContainerScreen;
import net.minecraft.client.renderer.RenderPipelines;
import net.minecraft.client.renderer.state.gui.GuiElementRenderState;
import net.minecraft.client.renderer.state.gui.GuiRenderState;
import net.minecraft.resources.Identifier;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.ItemStack;
import org.joml.Matrix3x2fStack;





















public final class GuiAnimationsAccess {
    private GuiAnimationsAccess() {}

    private static final long STALE_NANOS = 250_000_000L;
    private static final float MAX_FRAME_MS = 100f;
    private static final float FIRST_FRAME_MS = 16f;

    private static final int SLOTS = 9;
    private static final float SLOT = 20f;
    private static final float POP_SCALE = 0.55f;

    private static final float GLIDE_MS = 200f;
    private static final float POP_MS = 250f;

    private static volatile boolean open, fade, glide, pop;
    private static volatile int duration = 300;
    private static volatile float from = 0.92f;
    private static volatile float dim = 1f;
    private static volatile boolean chat;
    private static volatile float lift = 14f;
    private static volatile int chatDuration = 300;
    static volatile boolean status, animate, trail;
    private static volatile long configured;


    public static void configure(boolean openOn, int durationMs, float scaleFrom, boolean fadeOn,
                                 boolean glideOn, boolean popOn, float dimKept, boolean chatOn, float liftPx,
                                 int chatDurationMs, boolean statusOn, boolean animateOn, boolean trailOn) {
        if (!openOn && open) resetOpen();
        if (!glideOn && !popOn && (glide || pop)) resetHotbar();
        open = openOn;
        duration = durationMs;
        from = scaleFrom;
        fade = fadeOn;
        glide = glideOn;
        pop = popOn;
        dim = Math.clamp(dimKept, 0f, 1f);
        if (!chatOn && chat) snap(CHAT, 0f);
        chat = chatOn;
        lift = liftPx;
        chatDuration = chatDurationMs;
        if (!statusOn && status) GuiAnimationsStatus.reset();
        status = statusOn;
        animate = animateOn;
        trail = trailOn;
        configured = System.nanoTime();
    }

    static boolean live() {
        return NativeBridge.enabled && System.nanoTime() - configured <= STALE_NANOS;
    }






    private static final int PROGRESS = 0, SELECTION = 1, CHAT = 2, POP = 3;
    private static final int COUNT = POP + SLOTS;

    static final int EMPHASIZED = 0, DECELERATE = 1, ACCELERATE = 2;
    private static final float[] animFrom = new float[COUNT], animTo = new float[COUNT];
    private static final float[] animElapsed = new float[COUNT], animDuration = new float[COUNT];
    private static final int[] animEasing = new int[COUNT];

    static {
        snap(PROGRESS, 1f);
        snap(SELECTION, 0f);
        snap(CHAT, 0f);
        for (int i = 0; i < SLOTS; i++) snap(POP + i, 1f);
    }

    private static void snap(int slot, float value) {
        animFrom[slot] = value;
        animTo[slot] = value;
        animDuration[slot] = 0f;
        animElapsed[slot] = 0f;
    }

    private static void to(int slot, float target, float durationMs, int easing) {
        if (target == animTo[slot]) return;
        animFrom[slot] = get(slot);
        animTo[slot] = target;
        animDuration[slot] = Math.max(durationMs, 0f);
        animEasing[slot] = easing;
        animElapsed[slot] = 0f;
    }

    private static void update(int slot, float deltaMs) {
        if (done(slot)) return;
        animElapsed[slot] = Math.min(animElapsed[slot] + deltaMs, animDuration[slot]);
    }

    private static boolean done(int slot) {
        return animDuration[slot] <= 0f || animElapsed[slot] >= animDuration[slot];
    }

    private static float get(int slot) {
        if (animDuration[slot] <= 0f) return animTo[slot];
        double eased = ease(animEasing[slot], animElapsed[slot] / animDuration[slot]);
        return animFrom[slot] + (animTo[slot] - animFrom[slot]) * (float) eased;
    }

    static double ease(int easing, double t) {
        return switch (easing) {
            case DECELERATE -> cubicBezier(t, 0.05, 0.7, 0.1, 1.0);
            case ACCELERATE -> cubicBezier(t, 0.3, 0.0, 0.8, 0.15);
            default -> cubicBezier(t, 0.2, 0.0, 0.0, 1.0);
        };
    }

    private static double cubicBezier(double t, double x1, double y1, double x2, double y2) {
        if (t <= 0.0) return 0.0;
        if (t >= 1.0) return 1.0;
        return bezier(solveCurveX(t, x1, x2), y1, y2);
    }

    private static double bezier(double t, double a, double b) {
        double inverse = 1.0 - t;
        return 3.0 * inverse * inverse * t * a + 3.0 * inverse * t * t * b + t * t * t;
    }

    private static double bezierSlope(double t, double a, double b) {
        double inverse = 1.0 - t;
        return 3.0 * inverse * inverse * a + 6.0 * inverse * t * (b - a) + 3.0 * t * t * (1.0 - b);
    }

    private static double solveCurveX(double x, double x1, double x2) {
        double t = x;
        for (int i = 0; i < 8; i++) {
            double error = bezier(t, x1, x2) - x;
            if (Math.abs(error) < 1.0e-6) return t;
            double slope = bezierSlope(t, x1, x2);
            if (Math.abs(slope) < 1.0e-6) break;
            t -= error / slope;
        }
        double low = 0.0;
        double high = 1.0;
        t = x;
        while (low < high) {
            double value = bezier(t, x1, x2);
            if (Math.abs(value - x) < 1.0e-6) return t;
            if (value < x) low = t; else high = t;
            double next = (low + high) / 2.0;
            if (Math.abs(next - t) < 1.0e-9) break;
            t = next;
        }
        return t;
    }

    static float delta(long[] clock) {
        long now = System.nanoTime();
        float deltaMs = clock[0] == 0L ? FIRST_FRAME_MS : Math.min((now - clock[0]) / 1.0e6f, MAX_FRAME_MS);
        clock[0] = now;
        return deltaMs;
    }



    private static final long[] openClock = {0L};
    private static boolean available = true;
    private static Field strataField, upField, elementsField, glyphsField;


    private static int pendingStart = -1, pendingEnd = -1;
    private static float pendingAlpha = 1f;
    private static final Set<Object> faded = Collections.newSetFromMap(new IdentityHashMap<>());
    private static float fadedAlpha = 1f;
    private static final GuiAnimationsFade FADE = new GuiAnimationsFade();


    public static void onScreen(Screen screen) {
        try {
            if (!animatable(screen)) return;
            openClock[0] = 0L;
            snap(PROGRESS, 0f);
            to(PROGRESS, 1f, duration, DECELERATE);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] GUI open animation unavailable: ", error);
        }
    }





    private static boolean animatable(Screen screen) {
        if (screen == null || screen instanceof ChatScreen) return false;
        if (!open || !live()) return false;
        return screen instanceof AbstractContainerScreen<?> || screen instanceof PauseScreen;
    }

    private static void resetOpen() {
        snap(PROGRESS, 1f);
        pendingStart = pendingEnd = -1;
    }






    public static void screen(Screen screen, GuiGraphicsExtractor graphics, int mouseX, int mouseY, float a) {
        boolean animating = false;
        try {
            animating = animatable(screen) && !done(PROGRESS);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] GUI open animation unavailable: ", error);
        }
        if (!animating) {
            screen.extractRenderStateWithTooltipAndSubtitles(graphics, mouseX, mouseY, a);
            return;
        }
        update(PROGRESS, delta(openClock));
        float progress = get(PROGRESS);
        GuiRenderState state = fade ? renderState(graphics) : null;
        int start = state != null ? strata(state) : -1;
        Matrix3x2fStack pose = graphics.pose();
        float width = graphics.guiWidth();
        float height = graphics.guiHeight();
        float scale = from + (1f - from) * progress;
        pose.pushMatrix();
        pose.translate(width / 2f, height / 2f);
        pose.scale(scale, scale);
        pose.translate(-width / 2f, -height / 2f);
        try {
            screen.extractRenderStateWithTooltipAndSubtitles(graphics, mouseX, mouseY, a);
        } finally {
            pose.popMatrix();
            if (start >= 0) {
                int end = strata(state);
                if (end > start) {
                    pendingStart = start;
                    pendingEnd = end;
                    pendingAlpha = progress;


                    graphics.nextStratum();
                }
            }
        }
    }

    private static Field extractorStateField;


    private static GuiRenderState renderState(GuiGraphicsExtractor graphics) {
        if (!available) return null;
        try {
            if (extractorStateField == null) {
                extractorStateField = GuiGraphicsExtractor.class.getDeclaredField("guiRenderState");
                extractorStateField.setAccessible(true);
            }
            return (GuiRenderState) extractorStateField.get(graphics);
        } catch (Throwable error) {
            available = false;
            NativeBridge.warnOnce("[onyx] GUI open animation fell back to scaling: ", error);
            return null;
        }
    }


    private static int strata(GuiRenderState state) {
        if (!available || state == null) return -1;
        try {
            if (strataField == null) {
                strataField = GuiRenderState.class.getDeclaredField("strata");
                strataField.setAccessible(true);
                Class<?> node = Class.forName("net.minecraft.client.renderer.state.gui.GuiRenderState$Node",
                    false, GuiRenderState.class.getClassLoader());
                upField = node.getDeclaredField("up");
                elementsField = node.getDeclaredField("elementStates");
                glyphsField = node.getDeclaredField("glyphStates");
                upField.setAccessible(true);
                elementsField.setAccessible(true);
                glyphsField.setAccessible(true);
            }
            return ((List<?>) strataField.get(state)).size();
        } catch (Throwable error) {
            available = false;
            NativeBridge.warnOnce("[onyx] GUI open animation fell back to scaling: ", error);
            return -1;
        }
    }





    public static void collect(GuiRenderState state) {
        faded.clear();
        int start = pendingStart, end = pendingEnd;
        pendingStart = pendingEnd = -1;
        if (start < 0 || !available || state == null) return;
        try {
            List<?> strata = (List<?>) strataField.get(state);
            end = Math.min(end, strata.size());
            for (int i = start; i < end; i++) {
                for (Object node = strata.get(i); node != null; node = upField.get(node)) {
                    List<?> elements = (List<?>) elementsField.get(node);
                    if (elements != null) faded.addAll(elements);
                    List<?> glyphs = (List<?>) glyphsField.get(node);
                    if (glyphs != null) faded.addAll(glyphs);
                }
            }
            fadedAlpha = pendingAlpha;
        } catch (Throwable error) {
            faded.clear();
            available = false;
            NativeBridge.warnOnce("[onyx] GUI open animation fell back to scaling: ", error);
        }
    }


    public static void build(GuiElementRenderState element, VertexConsumer consumer) {
        if (faded.isEmpty() || !faded.contains(element)) {
            element.buildVertices(consumer);
            return;
        }
        RenderPipeline pipeline = element.pipeline();
        element.buildVertices(FADE.wrap(consumer, fadedAlpha,
            pipeline == RenderPipelines.GUI_TEXTURED_PREMULTIPLIED_ALPHA));
    }




    private static float dimKept() {
        return live() ? dim : 1f;
    }

    private static int scaleAlpha(int color, float factor) {
        return Math.round((color >>> 24) * factor) << 24 | color & 0xFFFFFF;
    }





    public static void dimGradient(GuiGraphicsExtractor graphics, int x0, int y0, int x1, int y1, int top, int bottom) {
        float kept = dimKept();
        if (kept <= 0f) return;
        graphics.fillGradient(x0, y0, x1, y1, scaleAlpha(top, kept), scaleAlpha(bottom, kept));
    }






    public static void dimTexture(GuiGraphicsExtractor graphics, RenderPipeline pipeline, Identifier texture,
                                  int x, int y, float u, float v, int width, int height,
                                  int textureWidth, int textureHeight) {
        float kept = Minecraft.getInstance().level == null ? 1f : dimKept();
        if (kept >= 1f) {
            graphics.blit(pipeline, texture, x, y, u, v, width, height, textureWidth, textureHeight);
            return;
        }
        if (kept <= 0f) return;
        graphics.blit(pipeline, texture, x, y, u, v, width, height, width, height, textureWidth, textureHeight,
            scaleAlpha(-1, kept));
    }





    private static final long[] chatClock = {0L};


    public static void liftBegin(GuiGraphicsExtractor graphics) {
        float offset = 0f;
        try {
            float deltaMs = delta(chatClock);
            if (chat && live()) {
                boolean opened = Minecraft.getInstance().gui.screen() instanceof ChatScreen;
                to(CHAT, opened ? 1f : 0f, chatDuration, opened ? DECELERATE : ACCELERATE);
                update(CHAT, deltaMs);
                offset = get(CHAT) * lift;
            } else {
                snap(CHAT, 0f);
            }
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Chat lift unavailable: ", error);
        }
        Matrix3x2fStack pose = graphics.pose();
        pose.pushMatrix();
        if (offset != 0f) pose.translate(0f, -offset);
    }


    public static void liftEnd(GuiGraphicsExtractor graphics) {
        graphics.pose().popMatrix();
    }



    private static final long[] hotbarClock = {0L};
    private static final ItemStack[] shown = new ItemStack[SLOTS];

    private static void resetHotbar() {
        snap(SELECTION, 0f);
        for (int i = 0; i < SLOTS; i++) {
            snap(POP + i, 1f);
            shown[i] = null;
        }
        hotbarClock[0] = 0L;
    }






    public static void selection(GuiGraphicsExtractor graphics, RenderPipeline pipeline, Identifier sprite,
                                 int x, int y, int width, int height) {
        float offset = 0f;
        try {
            if ((glide || pop) && live()) offset = advance(graphics, x);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Hotbar animation unavailable: ", error);
        }
        if (offset == 0f) {
            graphics.blitSprite(pipeline, sprite, x, y, width, height);
            return;
        }
        Matrix3x2fStack pose = graphics.pose();
        pose.pushMatrix();
        pose.translate(offset, 0f);
        graphics.blitSprite(pipeline, sprite, x, y, width, height);
        pose.popMatrix();
    }

    private static float advance(GuiGraphicsExtractor graphics, int x) {
        float deltaMs = delta(hotbarClock);

        int selected = Math.round((x - (graphics.guiWidth() / 2 - 92)) / SLOT);

        if (glide) {
            to(SELECTION, selected, GLIDE_MS, EMPHASIZED);
            update(SELECTION, deltaMs);
        } else {
            snap(SELECTION, selected);
        }

        Player player = Minecraft.getInstance().getCameraEntity() instanceof Player camera ? camera : null;
        for (int i = 0; i < SLOTS; i++) {
            ItemStack stack = player == null ? null : player.getInventory().getItem(i);
            if (stack != null && stack.isEmpty()) stack = null;



            if (changed(shown[i], stack)) {
                shown[i] = stack;
                if (pop && stack != null) {
                    snap(POP + i, POP_SCALE);
                    to(POP + i, 1f, POP_MS, EMPHASIZED);
                }
            }
            update(POP + i, deltaMs);
        }

        return glide ? (get(SELECTION) - selected) * SLOT : 0f;
    }


    private static boolean changed(ItemStack was, ItemStack now) {
        if (was == null || now == null) return was != now;
        return was.getItem() != now.getItem();
    }






    public static void item(GuiGraphicsExtractor graphics, LivingEntity owner, ItemStack stack,
                            int x, int y, int seed) {
        float grow = 1f;
        try {
            if (live()) {
                int dx = x - (graphics.guiWidth() / 2 - 88);
                int slot = dx / (int) SLOT;

                if (y == graphics.guiHeight() - 19 && dx % (int) SLOT == 0 && dx >= 0 && slot < SLOTS)
                    grow = get(POP + slot);
            }
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Hotbar animation unavailable: ", error);
        }
        if (grow == 1f) {
            graphics.item(owner, stack, x, y, seed);
            return;
        }
        Matrix3x2fStack pose = graphics.pose();
        float centerX = x + 8f;
        float centerY = y + 8f;
        pose.pushMatrix();
        pose.translate(centerX, centerY);
        pose.scale(grow, grow);
        pose.translate(-centerX, -centerY);
        graphics.item(owner, stack, x, y, seed);
        pose.popMatrix();
    }
}
