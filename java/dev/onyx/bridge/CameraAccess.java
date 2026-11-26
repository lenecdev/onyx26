package dev.onyx.bridge;

import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import net.minecraft.client.Camera;
import net.minecraft.client.CameraType;
import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Input;
import net.minecraft.world.phys.Vec3;












public final class CameraAccess {
    private CameraAccess() {}

    private static final int FORWARD = 1, BACK = 2, LEFT = 4, RIGHT = 8, UP = 16, DOWN = 32, SPRINT = 64;

    private static final double[] values = new double[9];

    private static boolean capture;

    private static double turnX, turnY;

    private static int mode;
    private static boolean hideHand;
    private static float yaw, pitch;
    private static double x, y, z;
    private static MethodHandle setPosition, setRotation;






    public static void turn(Object player, double dx, double dy) {
        if (capture) {
            turnX += dx;
            turnY += dy;
            return;
        }
        ((LocalPlayer) player).turn(dx, dy);
    }


    public static Input input(Input original) {
        return mode == 2 ? Input.EMPTY : original;
    }


    public static void begin(Object camera, float partial) {
        final double heldX = turnX, heldY = turnY;
        turnX = turnY = 0;
        try {
            Entity entity = ((Camera) camera).entity();
            Options options = Minecraft.getInstance().options;
            if (entity == null || options == null) { release(); return; }
            Vec3 eye = entity.getEyePosition(partial);
            int keys = (options.keyUp.isDown() ? FORWARD : 0) | (options.keyDown.isDown() ? BACK : 0)
                | (options.keyLeft.isDown() ? LEFT : 0) | (options.keyRight.isDown() ? RIGHT : 0)
                | (options.keyJump.isDown() ? UP : 0) | (options.keyShift.isDown() ? DOWN : 0)
                | (options.keySprint.isDown() ? SPRINT : 0);
            values[0] = eye.x; values[1] = eye.y; values[2] = eye.z;
            values[3] = entity.getViewYRot(partial);
            values[4] = entity.getViewXRot(partial);
            values[5] = heldX; values[6] = heldY;
            values[7] = keys;
            values[8] = options.getCameraType().ordinal();
            if (!NativeBridge.onCamera(values)) { release(); return; }


            mode = (int) values[0];
            yaw = (float) values[1];
            pitch = (float) values[2];
            x = values[3]; y = values[4]; z = values[5];
            int type = (int) values[6];
            CameraType[] types = CameraType.values();
            if (type >= 0 && type < types.length) options.setCameraType(types[type]);
            hideHand = mode == 2 && values[7] != 0;
            capture = mode != 0;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Free camera unavailable: ", error);
            release();
        }
    }

    private static void release() {
        mode = 0;
        capture = false;
        hideHand = false;
    }


    public static float yaw(float stock) { return mode != 0 ? yaw : stock; }


    public static float pitch(float stock) { return mode != 0 ? pitch : stock; }


    public static boolean detached(boolean stock) { return stock || mode == 2; }


    public static void place(Object camera) {
        if (mode != 2) return;
        try {
            if (setPosition == null) {
                MethodHandles.Lookup lookup = MethodHandles.privateLookupIn(Camera.class, MethodHandles.lookup());
                setRotation = lookup.findVirtual(Camera.class, "setRotation",
                    MethodType.methodType(void.class, float.class, float.class));
                setPosition = lookup.findVirtual(Camera.class, "setPosition",
                    MethodType.methodType(void.class, double.class, double.class, double.class));
            }
            setRotation.invoke((Camera) camera, yaw, pitch);
            setPosition.invoke((Camera) camera, x, y, z);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Free camera placement failed: ", error);
            release();
        }
    }


    public static boolean hideHand() { return hideHand; }


    public static void cameraType(int ordinal) {
        try {
            CameraType[] types = CameraType.values();
            Options options = Minecraft.getInstance().options;
            if (options != null && ordinal >= 0 && ordinal < types.length) options.setCameraType(types[ordinal]);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Could not restore the perspective: ", error);
        }
        release();
    }
}
