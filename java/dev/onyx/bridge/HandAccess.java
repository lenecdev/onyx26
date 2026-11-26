package dev.onyx.bridge;

import com.mojang.blaze3d.GpuFormat;
import com.mojang.blaze3d.platform.NativeImage;
import com.mojang.blaze3d.pipeline.RenderTarget;
import com.mojang.blaze3d.pipeline.TextureTarget;
import com.mojang.blaze3d.systems.RenderSystem;
import com.mojang.blaze3d.vertex.PoseStack;
import net.minecraft.client.Minecraft;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.feature.FeatureRenderDispatcher;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.client.renderer.rendertype.RenderType;
import net.minecraft.client.renderer.texture.TextureAtlasSprite;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.Identifier;
import net.minecraft.server.packs.resources.Resource;
import net.minecraft.tags.ItemTags;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.HumanoidArm;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.item.ItemStack;
import org.joml.Matrix4f;
import org.joml.Quaternionf;
import org.joml.Vector3f;
import org.joml.Vector3fc;
import org.joml.Vector4f;




























public final class HandAccess {
    private HandAccess() {}

    private static final float[][] trajectoryAnchors=new float[2][2];
    private static final long[] trajectoryAnchorTime=new long[2];

    public static float[] trajectoryAnchor(int hand) {
        return System.nanoTime()-trajectoryAnchorTime[hand]<100_000_000L
            ?trajectoryAnchors[hand]:null;
    }
    private static final long STALE_NANOS = 250_000_000L;

    private static final float EPSILON = 1.0e-4f;

    private static final float ANCHOR_X = 0.56f, ANCHOR_Y = -0.52f, ANCHOR_Z = -0.72f;

    private static final float ITEM_X = 1.13f / 16f, ITEM_Y = 3.2f / 16f, ITEM_Z = 1.13f / 16f;

    private static final float GRIP = 1.5f / 16f;
    private static final int X = 0, Y = 1, Z = 2, PITCH = 3, YAW = 4, ROLL = 5, SCALE = 6, FIELDS = 7;

    private static volatile boolean enabled;

    private static volatile float[] main = vanilla(), off = vanilla();
    private static volatile long configured;






    private static final int ANIMATION_FIELDS = 24;
    private static volatile float[] animation = new float[ANIMATION_FIELDS];

    private static final float BLOCK_SECONDS = 0.18f;

    private static float blockTravel;
    private static boolean blockRising;
    private static long blockClock;

    private static long autoblockSeen;

    private static final HandAttackClock[] attackClocks={new HandAttackClock(),new HandAttackClock()};

    private static float leanCombo;

    private static volatile boolean capture;

    private static volatile float mainOutline, offOutline;
    private static volatile int outlineRgb;

    private static volatile boolean armOutline;

    private static String spriteName;

    private static final int SPRITE_LIMIT = 32;

    private static float drawing, asked;
    private static boolean outlineFailed;
    private static RenderTarget mask, redirect;
    private static boolean failed;

    private static boolean drawnMain, drawnOff, mainRight = true;
    private static float wheel;






    private static final float[] boxes = {Float.NaN, Float.NaN, Float.NaN, Float.NaN, Float.NaN, Float.NaN, Float.NaN, Float.NaN};
    private static int drawingHand = -1;

    private static final Matrix4f boxMatrix = new Matrix4f();
    private static final Vector3f boxPoint = new Vector3f();
    private static float boxFocal, boxAspect, boxMinX, boxMinY, boxMaxX, boxMaxY;

    private static final float HUD_FOCAL = (float) (1.0 / Math.tan(Math.toRadians(35.0)));

    private static float[] vanilla() {
        float[] pose = new float[FIELDS];
        pose[SCALE] = 1f;
        return pose;
    }


    public static void configure(boolean on,
                                 float mx, float my, float mz, float mPitch, float mYaw, float mRoll, float mScale,
                                 float ox, float oy, float oz, float oPitch, float oYaw, float oRoll, float oScale,
                                 boolean grab, float mOutline, float oOutline, int rgb, float[] anim,
                                 boolean arm) {
        main = new float[] {mx, my, mz, mPitch, mYaw, mRoll, mScale};
        off = new float[] {ox, oy, oz, oPitch, oYaw, oRoll, oScale};
        enabled = on;
        capture = grab;
        mainOutline = Float.isFinite(mOutline) ? Math.clamp(mOutline, 0f, 1f) : 0f;
        offOutline = Float.isFinite(oOutline) ? Math.clamp(oOutline, 0f, 1f) : 0f;
        outlineRgb = rgb & 0xFFFFFF;
        armOutline = arm;
        animation = anim != null && anim.length == ANIMATION_FIELDS ? anim.clone() : new float[ANIMATION_FIELDS];
        configured = System.nanoTime();
    }





    public static float[] poll() {
        float[] out = new float[12];
        out[0] = drawnMain ? 1f : 0f;
        out[1] = drawnOff ? 1f : 0f;
        out[2] = mainRight ? 1f : 0f;
        out[3] = wheel;
        System.arraycopy(boxes, 0, out, 4, 8);
        java.util.Arrays.fill(boxes, Float.NaN);
        drawnMain = drawnOff = false;
        wheel = 0f;
        return out;
    }





    public static boolean scroll(double amount) {
        if (failed || !capture || !live() || !Double.isFinite(amount)) return false;
        wheel += (float) amount;
        return true;
    }

    private static boolean live() {
        return enabled && NativeBridge.enabled && System.nanoTime() - configured <= STALE_NANOS;
    }

    private static boolean isVanilla(float[] pose) {
        for (int i = 0; i < FIELDS; i++)
            if (Math.abs(pose[i] - (i == SCALE ? 1f : 0f)) > EPSILON) return false;
        return true;
    }






    public static void pose(Object stack, Object player, Object hand, Object held, float swing) {
        NoRenderAccess.shield(stack,held);
        drawing = 0f;
        drawingHand = -1;
        if (failed) return;
        try {
            boolean isMain = hand == InteractionHand.MAIN_HAND;
            if (!(stack instanceof PoseStack poses) || !(player instanceof LivingEntity entity)) return;

            if (!(held instanceof ItemStack item) || item.isEmpty() || item.has(DataComponents.MAP_ID)) return;

            HumanoidArm arm = isMain ? entity.getMainArm() : entity.getMainArm().getOpposite();

            if (isMain) drawnMain = true; else drawnOff = true;
            mainRight = entity.getMainArm() == HumanoidArm.RIGHT;
            drawingHand = isMain ? 0 : 1;
            if(!live())return;
            drawing = isMain ? mainOutline : offOutline;
            float[] pose = isMain ? main : off;
            float[] anim = animation;
            long now = System.nanoTime();

            float block = isMain ? blocking(anim, entity, hand, item, now) : 0f;
            float attack = attacking(isMain ? 0 : 1, anim, swing, now), combo = leanCombo;
            if (isVanilla(pose) && block == 0f && attack == 0f && combo == 0f) return;
            float side = arm == HumanoidArm.RIGHT ? 1f : -1f;
            float anchorX = side * ANCHOR_X;
            float scale = pose[SCALE];


            poses.translate(pose[X] + anim[1] * block + anchorX, pose[Y] + anim[2] * block + ANCHOR_Y,
                    pose[Z] + anim[3] * block + ANCHOR_Z);
            poses.mulPose(euler(pose[PITCH], pose[YAW], pose[ROLL]));
            poses.scale(scale, scale, scale);
            poses.translate(-anchorX, -ANCHOR_Y, -ANCHOR_Z);
            if (block != 0f || attack != 0f || combo != 0f) {






                Quaternionf turn = new Quaternionf();
                if (block != 0f) turn.slerp(euler(anim[4], anim[5], anim[6]), block);
                Quaternionf lean = euler(anim[11] * attack, anim[12] * attack, anim[13] * attack);
                if (anim[16] != 0f && block != 0f)
                    lean.slerp(euler(anim[17] * combo, anim[18] * combo, anim[19] * combo), Math.clamp(block, 0f, 1f));
                turn.mul(lean);
                Vector3f grip = grip(side);
                poses.translate(grip.x, grip.y, grip.z);
                poses.mulPose(turn);
                poses.translate(-grip.x, -grip.y, -grip.z);
            }
        } catch (Throwable error) {


            failed = true;
            NativeBridge.warnOnce("[onyx] Hand pose unavailable: ", error);
        }
    }






    private static Vector3f grip(float side) {
        Vector3f corner = new Vector3f((GRIP - 0.5f) * 0.68f, (GRIP - 0.5f) * 0.68f, 0f);
        new Quaternionf().rotationXYZ(0f, (float) Math.toRadians(-90f * side), (float) Math.toRadians(25f * side))
                .transform(corner);
        return corner.add(side * (ANCHOR_X + ITEM_X), ANCHOR_Y + ITEM_Y, ANCHOR_Z + ITEM_Z);
    }

    private static Quaternionf euler(float pitch, float yaw, float roll) {
        return new Quaternionf().rotationXYZ((float) Math.toRadians(pitch),
                (float) Math.toRadians(yaw), (float) Math.toRadians(roll));
    }





    private static float blocking(float[] anim, LivingEntity entity, Object hand, ItemStack item, long now) {
        float elapsed = blockClock == 0L ? 0f : Math.min(0.1f, (now - blockClock) / 1.0e9f);
        blockClock = now;
        if (anim[0] == 0f) {
            blockTravel = 0f;
            blockRising = false;
            return 0f;
        }
        int why;
        try {
            why = AuraBridge.blockIntent(entity, hand, item);
        } catch (Throwable error) {

            why = 0;
        }



        if ((why & 1) != 0) autoblockSeen = now;
        long grace = (long) (Math.max(0f, anim[22]) * 1.0e9f);
        boolean wanted = why != 0 || (autoblockSeen != 0L && now - autoblockSeen < grace);
        if (!wanted) autoblockSeen = 0L;
        blockRising = wanted;
        int type = (int) anim[9];
        float step = type == 4 ? 1f : elapsed * Math.max(0.05f, anim[8]) / BLOCK_SECONDS;
        blockTravel = Math.clamp(blockTravel + (wanted ? step : -step), 0f, 1f);


        return blockRising ? ease(type, blockTravel) : 1f - ease(type, 1f - blockTravel);
    }

    private static float ease(int type, float t) {
        return switch (type) {
            case 1 -> t;
            case 2 -> 1f - (1f - t) * (1f - t) * (1f - t);
            case 3 -> {
                float c1 = 1.70158f, c3 = c1 + 1f, u = t - 1f;
                yield 1f + c3 * u * u * u + c1 * u * u;
            }
            case 4 -> t;
            default -> t * t * (3f - 2f * t);
        };
    }






    private static float attacking(int hand, float[] anim, float swing, long now) {
        HandAttackClock clock=attackClocks[hand];
        clock.sample(now,Float.isFinite(swing) && swing>0f,swing,anim[23]!=0f,
            anim[10]!=0f,anim[14],anim[16]!=0f,anim[20]);
        leanCombo=curve((int)anim[21],clock.combo);
        return curve((int)anim[15],clock.attack);
    }


    private static float curve(int type, float p) {
        if (!(p >= 0f && p < 1f)) return 0f;
        return switch (type) {
            case 1 -> (float) Math.pow(Math.sin(p * Math.PI), 2);
            case 2 -> p < 0.25f ? 1f - (1f - p / 0.25f) * (1f - p / 0.25f)
                    : (1f - (p - 0.25f) / 0.75f) * (1f - (p - 0.25f) / 0.75f);
            case 3 -> 1f - Math.abs(2f * p - 1f);
            default -> (float) Math.sin(Math.sqrt(p) * Math.PI);
        };
    }


    private static boolean heldUse;









    public static boolean vanillaUsing(boolean using, Object player, Object hand, Object held) {
        heldUse = false;



        if (handBlocks(hand, held)) return false;
        if (using) return true;
        try {
            heldUse = held instanceof ItemStack item
                    && item.getUseAnimation() == net.minecraft.world.item.ItemUseAnimation.BLOCK
                    && (AuraBridge.blockIntent(player, hand, held) & 1) != 0;
        } catch (Throwable error) {
            heldUse = false;
        }
        return heldUse;
    }

    private static boolean handBlocks(Object hand, Object held) {
        if (failed || !live() || animation[0] == 0f || hand != InteractionHand.MAIN_HAND) return false;
        return held instanceof ItemStack item && item.is(ItemTags.SWORDS)
                && item.getUseAnimation() == net.minecraft.world.item.ItemUseAnimation.BLOCK;
    }


    public static int vanillaUseTicks(int ticks) {
        return heldUse ? Math.max(1, ticks) : ticks;
    }

    public static Object vanillaUsedHand(Object used, Object hand) {
        return heldUse ? hand : used;
    }


    private static boolean animating() {
        float[] anim = animation;
        return live() && (anim[0] != 0f || anim[10] != 0f || anim[16] != 0f);
    }






    public static float vanillaSwing(float swing, Object held) {
        return animating() && moved(held) ? 0f : swing;
    }


    public static float vanillaEquip(float equip, Object held) {
        return animating() && moved(held) ? 0f : equip;
    }

    private static boolean moved(Object held) {
        return held instanceof ItemStack item && !item.isEmpty() && !item.has(DataComponents.MAP_ID);
    }







    public static int[] sprite() {
        try {
            Minecraft minecraft = Minecraft.getInstance();
            String name = "diamond_sword";
            if (minecraft.player != null) {
                ItemStack held = minecraft.player.getMainHandItem();
                if (held.is(ItemTags.SWORDS)) {
                    Identifier key = BuiltInRegistries.ITEM.getKey(held.getItem());
                    if (key != null) name = key.getNamespace() + ":" + key.getPath();
                }
            }
            if (name.equals(spriteName)) return null;
            int[] pixels = spritePixels(minecraft, name);
            if (pixels == null && !name.equals("diamond_sword")) pixels = spritePixels(minecraft, "diamond_sword");

            spriteName = name;
            return pixels;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Hand preview sprite unavailable: ", error);
            spriteName = "";
            return null;
        }
    }

    private static int[] spritePixels(Minecraft minecraft, String name) throws java.io.IOException {
        int colon = name.indexOf(':');
        String namespace = colon < 0 ? "minecraft" : name.substring(0, colon), path = name.substring(colon + 1);
        java.util.Optional<Resource> resource = minecraft.getResourceManager()
                .getResource(Identifier.fromNamespaceAndPath(namespace, "textures/item/" + path + ".png"));
        if (resource.isEmpty()) return null;
        try (java.io.InputStream in = resource.get().open(); NativeImage image = NativeImage.read(in)) {

            int width = image.getWidth();
            if (width <= 0 || image.getHeight() < width) return null;
            int side = Math.min(width, SPRITE_LIMIT);
            int[] out = new int[1 + side * side];
            out[0] = side;
            for (int y = 0; y < side; y++)
                for (int x = 0; x < side; x++)
                    out[1 + y * side + x] = image.getPixel(x * width / side, y * width / side);
            return out;
        }
    }







    public static int outlineColor(int stock, Object state, Object stack) {
        int hand = drawingHand;
        drawingHand = -1;
        if (hand >= 0 && !failed) box(hand, state, stack);
        float strength = drawing;
        drawing = 0f;
        if (stock != 0 || outlineFailed || !(strength > 0.002f) || !live()) return stock;
        float top = Math.max(mainOutline, offOutline);
        asked = Math.max(asked, strength);
        float shade = top > 0f ? 0.45f + 0.55f * Math.min(1f, strength / top) : 1f;
        int rgb = outlineRgb;
        int r = Math.round(((rgb >> 16) & 0xFF) * shade), g = Math.round(((rgb >> 8) & 0xFF) * shade),
                b = Math.round((rgb & 0xFF) * shade);

        return 0xFF000000 | (r << 16) | (g << 8) | b;
    }







    private static void box(int hand, Object state, Object stack) {
        if (!(state instanceof ItemStackRenderState item) || !(stack instanceof PoseStack poses)) return;
        try {
            RenderTarget main = Minecraft.getInstance().gameRenderer.mainRenderTarget();
            if (main == null || main.width <= 0 || main.height <= 0) return;
            boxMatrix.set(RenderSystem.getModelViewStack()).mul(poses.last().pose());
            boxFocal = HUD_FOCAL;
            boxAspect = (float) main.width / main.height;
            boxMinX = boxMinY = Float.POSITIVE_INFINITY;
            boxMaxX = boxMaxY = Float.NEGATIVE_INFINITY;
            item.visitExtents(HandAccess::boxPoint);
            if (!(boxMinX <= boxMaxX) || !(boxMinY <= boxMaxY)) return;
            trajectoryAnchors[hand][0]=(boxMinX+boxMaxX)*.5f;
            trajectoryAnchors[hand][1]=(boxMinY+boxMaxY)*.5f;
            trajectoryAnchorTime[hand]=System.nanoTime();
            boxes[hand * 4] = boxMinX;
            boxes[hand * 4 + 1] = boxMinY;
            boxes[hand * 4 + 2] = boxMaxX;
            boxes[hand * 4 + 3] = boxMaxY;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Hand item bounds unavailable: ", error);
        }
    }

    private static void boxPoint(Vector3fc point) {
        Vector3f eye = boxMatrix.transformPosition(point.x(), point.y(), point.z(), boxPoint);
        float depth = -eye.z;
        if (!(depth > 0.01f)) return;
        float x = boxFocal / boxAspect * eye.x / depth, y = boxFocal * eye.y / depth;
        if (!Float.isFinite(x) || !Float.isFinite(y)) return;
        boxMinX = Math.min(boxMinX, x);
        boxMinY = Math.min(boxMinY, y);
        boxMaxX = Math.max(boxMaxX, x);
        boxMaxY = Math.max(boxMaxY, y);
    }






    public static void submitArm(SubmitNodeCollector collector, ModelPart part, PoseStack poses, RenderType type,
                                 int light, int overlay, TextureAtlasSprite sprite) {
        int outline = 0;
        if (armOutline && !outlineFailed && live()) {
            outline = 0xFF000000 | outlineRgb;
            asked = Math.max(asked, 1f);
        }
        collector.submitModelPart(part, poses, type, light, overlay, sprite, -1, null, outline);
    }


    public static Object outlineTarget() {
        return redirect;
    }






    public static void outline(Object frame) {
        float strength = asked;
        asked = 0f;
        if (!(strength > 0.002f) || outlineFailed || !(frame instanceof FeatureRenderDispatcher.PreparedFrame prepared)) return;
        try {
            RenderTarget main = Minecraft.getInstance().gameRenderer.mainRenderTarget();
            if (main == null || main.width <= 0 || main.height <= 0) return;
            if (mask == null) mask = new TextureTarget("Onyx hand outline", main.width, main.height, true, GpuFormat.RGBA8_UNORM);
            else if (mask.width != main.width || mask.height != main.height) mask.resize(main.width, main.height);

            RenderSystem.getDevice().createCommandEncoder().clearColorAndDepthTextures(
                    mask.getColorTexture(), new Vector4f(0f), mask.getDepthTexture(), 0.0);
            redirect = mask;
            try {
                prepared.executeOutline();
            } finally {
                redirect = null;
            }

            NativeBridge.onHandOutline(mask, main.getColorTextureView(), main.getDepthTextureView(), strength, boxes);
        } catch (Throwable error) {

            outlineFailed = true;
            redirect = null;
            NativeBridge.warnOnce("[onyx] Hand outline unavailable: ", error);
        }
    }
}
