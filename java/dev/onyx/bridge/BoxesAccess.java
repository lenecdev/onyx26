package dev.onyx.bridge;

import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.item.ItemEntity;
import net.minecraft.world.entity.monster.Enemy;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix4f;






public final class BoxesAccess {
    private BoxesAccess() {}

    public static final int HEADER = 17;



    public static final int STRIDE = 8;
    public static final int PLAYER = 1, LIVING = 2, ITEM = 4, HOSTILE = 8, SELF = 16;




    public static double[] snapshot(double range, int limit) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null || !(range > 0) || limit <= 0) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        if (limit > 4096) limit = 4096;
        float partialTick = client.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        Vec3 eye = camera.position();
        Entity self = camera.entity();
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        double[] out = new double[HEADER + limit * STRIDE];
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        double furthest = range * range;
        int count = 0;
        for (Entity entity : level.entitiesForRendering()) {
            if (count >= limit) break;
            if (entity == null || entity.isRemoved() || GameAccess.npc(entity)) continue;
            Vec3 at = entity.getPosition(partialTick);
            double dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
            double squared = dx * dx + dy * dy + dz * dz;
            if (!(squared <= furthest)) continue;
            int flags = 0;
            if (entity instanceof Player) flags |= PLAYER;
            if (entity instanceof LivingEntity) flags |= LIVING;
            if (entity instanceof ItemEntity) flags |= ITEM;
            if (entity instanceof Enemy) flags |= HOSTILE;
            if (entity == self) flags |= SELF;
            int base = HEADER + count * STRIDE;
            out[base] = dx;
            out[base + 1] = dy;
            out[base + 2] = dz;
            out[base + 3] = entity.getBbWidth();
            out[base + 4] = entity.getBbHeight();
            out[base + 5] = Math.sqrt(squared);
            out[base + 6] = flags;
            out[base + 7] = entity.getId();
            count++;
        }
        out[0] = count;
        return out;
    }
}
