package dev.onyx.bridge;

import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.gui.screens.inventory.InventoryScreen;
import net.minecraft.client.player.AbstractClientPlayer;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.phys.Vec3;
import org.joml.Vector3fc;





public final class ArrowsAccess {
    private ArrowsAccess() {}


    public static final int HEADER = 5;


    public static final int STRIDE = 3;




    public static double[] snapshot(double range) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        LocalPlayer self = client.player;
        if (level == null || self == null) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        float partialTick = client.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        Vec3 eye = camera.position();
        Vector3fc forward = camera.forwardVector();
        double yaw = Math.toDegrees(Math.atan2(-forward.x(), forward.z()));

        java.util.List<AbstractClientPlayer> players = level.players();
        double[] out = new double[HEADER + players.size() * STRIDE];
        out[1] = client.options.getCameraType().isFirstPerson() ? 1 : 0;
        out[2] = client.gui.screen() instanceof InventoryScreen ? 1 : 0;
        out[3] = yaw;
        out[4] = Math.max(1, client.getWindow().getGuiScale());
        int count = 0;
        for (AbstractClientPlayer player : players) {
            if (player == null || player == self || GameAccess.npc(player)) continue;
            if (!player.isAlive() || player.isInvisible()) continue;
            if (self.distanceTo(player) > range) continue;
            Vec3 at = player.getPosition(partialTick);
            int base = HEADER + count++ * STRIDE;
            out[base] = at.x - eye.x;
            out[base + 1] = at.z - eye.z;
            out[base + 2] = friend(player) ? 1 : 0;
        }
        out[0] = count;
        return out;
    }

    private static boolean friend(AbstractClientPlayer player) {
        try {
            return NativeBridge.onGlowFriend(player.getGameProfile().name());
        } catch (Throwable error) {
            return false;
        }
    }
}
