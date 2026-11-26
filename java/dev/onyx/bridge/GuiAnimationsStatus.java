package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.renderer.RenderPipelines;
import net.minecraft.resources.Identifier;
import net.minecraft.tags.FluidTags;
import net.minecraft.world.effect.MobEffects;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.entity.player.Player;
import org.joml.Matrix3x2fStack;


















public final class GuiAnimationsStatus {
    private GuiAnimationsStatus() {}

    private static final int ROW = 10;
    private static final int ICON_STEP = 8;
    private static final int SPRITE = 9;
    private static final int ROW_GAP = 1;


    private static final float LOW = 0.2f;
    private static final float PULSE_SPEED = 0.006f;
    private static final float PULSE_DEPTH = 0.25f;


    private static final float SHAKE = 1.6f;
    private static final float SHAKE_DECAY = 0.006f;

    private static final float POP_SCALE = 0.6f;

    private static final float POP_MS = 250f;
    private static final float FILL_MS = 200f;
    private static final float GHOST_MS = 500f;


    private static final float STAGGER_MS = 22f;

    private static final float SETTLED_MS = POP_MS + ROW * STAGGER_MS + 1f;

    private static final float TRAIL_ALPHA = 0.45f;

    private static final int HEALTH = 0, ABSORPTION = 1, ARMOR = 2, FOOD = 3, AIR = 4, MOUNT = 5;
    private static final int TRACKS = 6;

    private static final float[] target = new float[TRACKS];
    private static final float[] sinceGain = new float[TRACKS];

    private static final float[] fillFrom = new float[TRACKS], fillTo = new float[TRACKS];
    private static final float[] fillElapsed = new float[TRACKS], fillDuration = new float[TRACKS];
    private static final float[] ghostFrom = new float[TRACKS], ghostTo = new float[TRACKS];
    private static final float[] ghostElapsed = new float[TRACKS], ghostDuration = new float[TRACKS];

    private static final long[] clock = {0L};
    private static float clockMs;
    private static float shake;
    private static float lastHealth = -1f;
    private static float maxHealth = 20f;
    private static float absorptionPoints;

    static {
        reset();
    }

    static void reset() {
        for (int i = 0; i < TRACKS; i++) {
            target[i] = 0f;
            sinceGain[i] = SETTLED_MS;
            fillFrom[i] = fillTo[i] = fillElapsed[i] = fillDuration[i] = 0f;
            ghostFrom[i] = ghostTo[i] = ghostElapsed[i] = ghostDuration[i] = 0f;
        }
        shake = 0f;
        lastHealth = -1f;
        clock[0] = 0L;
    }



    private static void set(int track, float value, float maximum) {
        float wanted = maximum <= 0f ? 0f : Math.clamp(value / maximum, 0f, 1f);
        if (wanted > target[track]) sinceGain[track] = 0f;
        target[track] = wanted;
    }

    private static float fill(int track) {
        return value(fillFrom[track], fillTo[track], fillElapsed[track], fillDuration[track],
            GuiAnimationsAccess.EMPHASIZED);
    }

    private static float ghost(int track) {
        return value(ghostFrom[track], ghostTo[track], ghostElapsed[track], ghostDuration[track],
            GuiAnimationsAccess.ACCELERATE);
    }

    private static float value(float from, float to, float elapsed, float duration, int easing) {
        if (duration <= 0f) return to;
        return from + (to - from) * (float) GuiAnimationsAccess.ease(easing, elapsed / duration);
    }

    private static void update(int track, float deltaMs) {
        sinceGain[track] = Math.min(sinceGain[track] + deltaMs, SETTLED_MS);

        float wanted = target[track];
        if (wanted != fillTo[track]) {
            fillFrom[track] = fill(track);
            fillTo[track] = wanted;
            fillDuration[track] = FILL_MS;
            fillElapsed[track] = 0f;
        }
        fillElapsed[track] = Math.min(fillElapsed[track] + deltaMs, fillDuration[track]);



        if (wanted >= ghost(track)) {
            float snap = Math.max(wanted, fill(track));
            ghostFrom[track] = ghostTo[track] = snap;
            ghostElapsed[track] = ghostDuration[track] = 0f;
        } else {
            if (wanted != ghostTo[track]) {
                ghostFrom[track] = ghost(track);
                ghostTo[track] = wanted;
                ghostDuration[track] = GHOST_MS;
                ghostElapsed[track] = 0f;
            }
            ghostElapsed[track] = Math.min(ghostElapsed[track] + deltaMs, ghostDuration[track]);
        }
    }




    private static boolean active() {
        return GuiAnimationsAccess.status && GuiAnimationsAccess.live();
    }





    public static boolean health(GuiGraphicsExtractor graphics) {
        if (!active()) return false;
        try {
            Player player = Minecraft.getInstance().getCameraEntity() instanceof Player camera ? camera : null;
            if (player == null) return true;
            float deltaMs = GuiAnimationsAccess.delta(clock);
            clockMs = (clockMs + deltaMs) % 100_000f;
            sample(player);
            for (int i = 0; i < TRACKS; i++) update(i, deltaMs);
            shake = Math.max(0f, shake - deltaMs * SHAKE_DECAY);
            draw(graphics, player);
            return true;
        } catch (Throwable error) {
            GuiAnimationsAccess.status = false;
            NativeBridge.warnOnce("[onyx] Status bar animation unavailable: ", error);
            return false;
        }
    }






    public static boolean vehicle() {
        if (!active()) return false;
        try {
            Minecraft client = Minecraft.getInstance();
            return client.gameMode != null && client.gameMode.canHurtPlayer();
        } catch (Throwable error) {
            return false;
        }
    }



    private static void sample(Player player) {
        maxHealth = Math.max((float) player.getAttributeValue(Attributes.MAX_HEALTH), 1f);
        absorptionPoints = Math.max(player.getAbsorptionAmount(), 0f);

        float current = player.getHealth();

        set(HEALTH, current, maxHealth);
        set(ABSORPTION, absorptionPoints, maxHealth);
        set(ARMOR, player.getArmorValue(), 20f);
        set(FOOD, player.getFoodData().getFoodLevel(), 20f);
        int maxAir = player.getMaxAirSupply();
        set(AIR, underwater(player) ? Math.clamp(player.getAirSupply(), 0, maxAir) : maxAir, maxAir);

        LivingEntity ridden = mount(player);
        if (ridden != null) set(MOUNT, ridden.getHealth(), ridden.getMaxHealth());



        float pool = current + absorptionPoints;
        if (GuiAnimationsAccess.animate && lastHealth >= 0f && pool < lastHealth - 0.01f) shake = 1f;
        lastHealth = pool;
    }


    private static LivingEntity mount(Player player) {
        return player.getVehicle() instanceof LivingEntity living && living.showVehicleHealth() ? living : null;
    }

    private static boolean underwater(Player player) {
        return player.isEyeInFluid(FluidTags.WATER) || player.getAirSupply() < player.getMaxAirSupply();
    }


    private static float jolt() {
        if (shake <= 0f) return 0f;
        return (float) Math.sin(clockMs * 0.05f) * SHAKE * shake;
    }


    private static float pulse() {
        if (!GuiAnimationsAccess.animate || fill(HEALTH) > LOW) return 1f;
        return 1f - PULSE_DEPTH * (0.5f + 0.5f * (float) Math.sin(clockMs * PULSE_SPEED * Math.PI));
    }



    private static Identifier hud(String path) {
        return Identifier.withDefaultNamespace("hud/" + path);
    }

    private static void draw(GuiGraphicsExtractor graphics, Player player) {
        int left = graphics.guiWidth() / 2 - 91;
        int right = graphics.guiWidth() / 2 + 91;
        int rowY = graphics.guiHeight() - 39;

        float heartsTop = healthRows(graphics, player, left, rowY);

        boolean hunger = player.hasEffect(MobEffects.HUNGER);
        if (mount(player) != null) {
            iconRow(graphics, hud("heart/vehicle_container"), hud("heart/vehicle_full"), MOUNT, right, rowY, false);
        } else {
            iconRow(graphics, hud(hunger ? "food_empty_hunger" : "food_empty"),
                hud(hunger ? "food_full_hunger" : "food_full"), FOOD, right, rowY, false);
        }

        if (player.getArmorValue() > 0)
            iconRow(graphics, hud("armor_empty"), hud("armor_full"), ARMOR, left,
                Math.round(heartsTop) - SPRITE - ROW_GAP, true);
        if (underwater(player))
            iconRow(graphics, hud("air_empty"), hud("air"), AIR, right, rowY - SPRITE - ROW_GAP, false);
    }






    private static float healthRows(GuiGraphicsExtractor graphics, Player player, int left, int baseY) {
        boolean hardcore = player.level().getLevelData().isHardcore();
        String type = player.hasEffect(MobEffects.POISON) ? "poisoned_"
            : player.hasEffect(MobEffects.WITHER) ? "withered_"
            : player.isFullyFrozen() ? "frozen_" : "";
        String mode = hardcore ? "hardcore_" : "";
        Identifier container = hud(hardcore ? "heart/container_hardcore" : "heart/container");
        Identifier hearts = hud("heart/" + type + mode + "full");
        Identifier golden = hud("heart/" + (type.equals("withered_") ? type : "absorbing_") + mode + "full");

        float totalPoints = maxHealth + absorptionPoints;
        int icons = Math.max(1, (int) Math.ceil(totalPoints / 2f));
        int rows = Math.max(1, (int) Math.ceil(icons / (float) ROW));

        float rowStep = Math.max(10f - (rows - 2), 3f);

        float animatedHealth = fill(HEALTH) * maxHealth;
        float animatedTrail = ghost(HEALTH) * maxHealth;


        float shieldTo = maxHealth + fill(ABSORPTION) * maxHealth;
        float shieldTrailTo = maxHealth + ghost(ABSORPTION) * maxHealth;

        int firstGolden = (int) Math.floor(maxHealth / 2f);
        boolean pop = GuiAnimationsAccess.animate;
        boolean trail = GuiAnimationsAccess.trail;
        float offsetX = jolt();
        float alpha = pulse();

        for (int i = 0; i < icons; i++) {
            float x = left + i % ROW * ICON_STEP;
            float y = baseY - i / ROW * rowStep;
            float low = i * 2f;
            boolean shielded = low >= maxHealth;
            float grow = pop ? stagger(shielded ? Math.max(i - firstGolden, 0) : i % ROW,
                shielded ? ABSORPTION : HEALTH) : 1f;

            Matrix3x2fStack pose = begin(graphics, x + offsetX, y, grow);
            graphics.blitSprite(RenderPipelines.GUI_TEXTURED, container, 0, 0, SPRITE, SPRITE, white(alpha));
            if (trail) {
                slice(graphics, hearts, 0f, part(animatedTrail - low), TRAIL_ALPHA * alpha);
                slice(graphics, golden, part(maxHealth - low), part(shieldTrailTo - low), TRAIL_ALPHA * alpha);
            }
            slice(graphics, hearts, 0f, part(animatedHealth - low), alpha);
            slice(graphics, golden, part(maxHealth - low), part(shieldTo - low), alpha);
            pose.popMatrix();
        }

        return baseY - (rows - 1) * rowStep;
    }


    private static float part(float points) {
        return Math.clamp(points / 2f, 0f, 1f);
    }






    private static void iconRow(GuiGraphicsExtractor graphics, Identifier container, Identifier full,
                                int track, int anchor, int y, boolean leftToRight) {
        float filled = fill(track) * ROW;
        float trailing = ghost(track) * ROW;
        boolean pop = GuiAnimationsAccess.animate;
        boolean trail = GuiAnimationsAccess.trail;

        for (int i = 0; i < ROW; i++) {
            int x = leftToRight ? anchor + i * ICON_STEP : anchor - i * ICON_STEP - SPRITE;
            float grow = pop ? stagger(i, track) : 1f;

            Matrix3x2fStack pose = begin(graphics, x, y, grow);
            graphics.blitSprite(RenderPipelines.GUI_TEXTURED, container, 0, 0, SPRITE, SPRITE);
            if (trail) held(graphics, full, Math.clamp(trailing - i, 0f, 1f), leftToRight, TRAIL_ALPHA);
            held(graphics, full, Math.clamp(filled - i, 0f, 1f), leftToRight, 1f);
            pose.popMatrix();
        }
    }


    private static Matrix3x2fStack begin(GuiGraphicsExtractor graphics, float x, float y, float grow) {
        Matrix3x2fStack pose = graphics.pose();
        pose.pushMatrix();
        pose.translate(x, y);
        if (grow != 1f) {
            pose.translate(SPRITE / 2f, SPRITE / 2f);
            pose.scale(grow, grow);
            pose.translate(-SPRITE / 2f, -SPRITE / 2f);
        }
        return pose;
    }





    private static void held(GuiGraphicsExtractor graphics, Identifier sprite, float amount,
                             boolean leftToRight, float alpha) {
        if (amount <= 0f) return;
        if (leftToRight) slice(graphics, sprite, 0f, amount, alpha);
        else slice(graphics, sprite, 1f - amount, 1f, alpha);
    }


    private static void slice(GuiGraphicsExtractor graphics, Identifier sprite, float from, float to, float alpha) {
        int start = Math.round(from * SPRITE);
        int end = Math.round(to * SPRITE);
        if (end <= start) return;
        if (start == 0 && end == SPRITE) {
            graphics.blitSprite(RenderPipelines.GUI_TEXTURED, sprite, 0, 0, SPRITE, SPRITE, white(alpha));
        } else {
            graphics.blitSprite(RenderPipelines.GUI_TEXTURED, sprite, SPRITE, SPRITE, start, 0, start, 0,
                end - start, SPRITE, white(alpha));
        }
    }

    private static int white(float alpha) {
        return Math.round(Math.clamp(alpha, 0f, 1f) * 255f) << 24 | 0xFFFFFF;
    }


    private static float stagger(int index, int track) {
        float since = sinceGain[track] - index * STAGGER_MS;
        if (since < 0f) return POP_SCALE;
        if (since >= POP_MS) return 1f;
        return POP_SCALE + (1f - POP_SCALE)
            * (float) GuiAnimationsAccess.ease(GuiAnimationsAccess.DECELERATE, since / POP_MS);
    }
}
