package dev.onyx.bridge;

import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.AbstractClientPlayer;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix4f;






public final class JumpCirclesAccess {
    private JumpCirclesAccess() {}


    public static final int HEADER = 21;

    public static final int STRIDE = 6;




    public static double[] snapshot(boolean others) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        LocalPlayer self = client.player;
        if (level == null || self == null) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        java.util.List<AbstractClientPlayer> players = level.players();
        double[] out = new double[HEADER + (players.size() + 1) * STRIDE];
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        Vec3 eye = camera.position();
        out[17] = eye.x; out[18] = eye.y; out[19] = eye.z;
        out[20] = System.identityHashCode(level);
        int count = 0;
        if (self.isAlive()) count = put(out, count, self, self.getDeltaMovement().y);
        if (others)
            for (AbstractClientPlayer player : players) {
                if (player == null || player == self || !player.isAlive()) continue;
                if (count > players.size()) break;


                count = put(out, count, player, 0);
            }
        out[0] = count;
        return out;
    }

    private static int put(double[] out, int count, AbstractClientPlayer player, double rise) {
        int base = HEADER + count * STRIDE;
        out[base] = player.getId();
        out[base + 1] = player.onGround() ? 1 : 0;
        out[base + 2] = player.getX();
        out[base + 3] = player.getY();
        out[base + 4] = player.getZ();
        out[base + 5] = rise;
        return count + 1;
    }
}
