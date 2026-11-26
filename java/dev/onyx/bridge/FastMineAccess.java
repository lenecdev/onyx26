package dev.onyx.bridge;

import java.lang.reflect.Field;
import net.minecraft.client.Minecraft;
import net.minecraft.world.item.Items;


public class FastMineAccess extends LagAccess {
    protected FastMineAccess() {}
    public static boolean fmCreative() {
        var mode = Minecraft.getInstance().gameMode;
        return mode == null || mode.getPlayerMode().isCreative();
    }

    public static boolean fmLeftDown() throws ReflectiveOperationException {
        if (leftPressed == null) {
            leftPressed = Minecraft.getInstance().mouseHandler.getClass().getDeclaredField("isLeftPressed");
            leftPressed.setAccessible(true);
        }
        return leftPressed.getBoolean(Minecraft.getInstance().mouseHandler);
    }
    public static boolean fmShears() {
        var player = Minecraft.getInstance().player;
        return player != null && player.getMainHandItem().is(Items.SHEARS);
    }
    private static Field destroyProgress, destroyDelay, leftPressed;
    private static Field progressField() throws ReflectiveOperationException {
        if (destroyProgress == null) {
            destroyProgress = net.minecraft.client.multiplayer.MultiPlayerGameMode.class.getDeclaredField("destroyProgress");
            destroyProgress.setAccessible(true);
        }
        return destroyProgress;
    }
    private static Field delayField() throws ReflectiveOperationException {
        if (destroyDelay == null) {
            destroyDelay = net.minecraft.client.multiplayer.MultiPlayerGameMode.class.getDeclaredField("destroyDelay");
            destroyDelay.setAccessible(true);
        }
        return destroyDelay;
    }
    public static float fmProgress() throws ReflectiveOperationException {
        return progressField().getFloat(Minecraft.getInstance().gameMode);
    }
    public static void fmProgress(float value) throws ReflectiveOperationException {
        progressField().setFloat(Minecraft.getInstance().gameMode, value);
    }
    public static int fmHitDelay() throws ReflectiveOperationException {
        return delayField().getInt(Minecraft.getInstance().gameMode);
    }
    public static void fmHitDelay(int value) throws ReflectiveOperationException {
        delayField().setInt(Minecraft.getInstance().gameMode, value);
    }
}
