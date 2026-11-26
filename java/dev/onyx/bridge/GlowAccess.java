package dev.onyx.bridge;

import com.mojang.blaze3d.framegraph.FrameGraphBuilder;
import com.mojang.blaze3d.pipeline.RenderTarget;
import com.mojang.blaze3d.textures.GpuTextureView;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.PostChain;
import net.minecraft.client.renderer.entity.state.EntityRenderState;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.decoration.ArmorStand;
import net.minecraft.world.entity.item.ItemEntity;
import net.minecraft.world.entity.monster.Enemy;
import net.minecraft.world.entity.player.Player;












public final class GlowAccess {
    private GlowAccess() {}


    private static final int PLAYER = 1, LIVING = 2, ITEM = 4, HOSTILE = 8, SELF = 16;
    private static final int TEAM = 128, INERT = 256, FRIEND = 512;











    public static volatile boolean owns;


    public static final int LIGHTS = 32;







    private static final double[] lights = new double[LIGHTS * 7];
    private static int lightCount;


    public static int takeLights(double[] out) {
        int count = out == null ? 0 : Math.min(lightCount, out.length / 7);
        if (count > 0) System.arraycopy(lights, 0, out, 0, count * 7);
        lightCount = 0;
        return count;
    }









    public static void outlinePost(PostChain chain, FrameGraphBuilder builder, int width,
                                   int height, PostChain.TargetBundle targets) {
        if (owns) return;
        if (chain != null) chain.addToFrame(builder, width, height, targets);
    }














    public static void outline(EntityRenderState state, Entity entity) {
        try {
            if (state == null || entity == null) return;
            Minecraft client = Minecraft.getInstance();
            if (client == null) return;
            Camera camera = client.gameRenderer.mainCamera();
            if (camera == null || !camera.isInitialized()) return;
            int color = NativeBridge.onGlowOutline(
                flags(client, entity, camera.entity(), camera.isDetached()), state.outlineColor);
            if (color != 0) {
                state.outlineColor = color;
                if (lightCount < LIGHTS) {
                    int at = lightCount++ * 7;
                    lights[at] = state.x;
                    lights[at + 1] = state.y;
                    lights[at + 2] = state.z;
                    lights[at + 3] = color & 0xFFFFFF;
                    lights[at + 4] = entity.getId();
                    lights[at + 5] = state.boundingBoxWidth;
                    lights[at + 6] = state.boundingBoxHeight;
                }
            }
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Glow outline unavailable: ", error);
        }
    }















    public static void composite(RenderTarget outline, GpuTextureView color, GpuTextureView depth) {
        boolean drawn = false;
        try {
            drawn = NativeBridge.onGlowComposite(outline, color);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Glow composite unavailable: ", error);
        }
        if (!drawn && outline != null) outline.blitAndBlendToTexture(color, depth);
    }







    private static int flags(Minecraft client, Entity entity, Entity self, boolean detached) {
        int flags = 0;
        if (entity instanceof LivingEntity) flags |= LIVING;
        if (entity instanceof ItemEntity) flags |= ITEM;
        if (entity instanceof Enemy) flags |= HOSTILE;
        if (!entity.isAlive() || entity instanceof ArmorStand || GameAccess.npc(entity)) flags |= INERT;
        if (entity instanceof Player player) {
            flags |= PLAYER;
            if (player.isSpectator()) flags |= INERT;
        }
        if (entity == self) {





            if (detached) flags |= SELF;
            else flags |= INERT;
            return flags;
        }
        if ((flags & PLAYER) != 0 && client.player != null) {
            if (friend(entity)) flags |= FRIEND;
            else if (client.player.isAlliedTo(entity)) flags |= TEAM;
        }
        return flags;
    }


    private static boolean friend(Entity other) {
        try {
            return NativeBridge.onGlowFriend(other.getName().getString());
        } catch (Throwable error) {
            return false;
        }
    }
}
