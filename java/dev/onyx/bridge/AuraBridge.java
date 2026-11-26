package dev.onyx.bridge;

import net.minecraft.world.phys.Vec3;
import net.minecraft.world.entity.player.Input;
import net.minecraft.world.entity.Entity;


public final class AuraBridge {
    private AuraBridge() {}

    public static native float[] projectileRotation(Object entity, Object stack, float partial);
    public static native void start();
    public static native void gameTick();
    public static native void tick(Object entity);
    public static native boolean bedMining();
    public static native void afterJump(Object entity);
    public static native boolean safeWalk(boolean original, Object entity);

    public static native boolean edgeFall(boolean original, Object entity, double dx, double dz, double distance);

    public static native double noSlowWater(double efficiency, Object entity);
    public static native float noSlowLava(float speed, Object entity);

    public static native boolean noSlowStuck(Object entity, Object state);
    public static native float noSlowSpeed(float factor, Object entity);
    public static native float noSlowJump(float factor, Object entity);
    public static native boolean noSlowCareful(boolean original, Object entity);
    public static native boolean noSlowPush(boolean original, Object entity);

    public static native boolean noSlowBubble(Object entity, boolean inside);
    public static native boolean networkSprint(boolean original, Object entity);
    public static native boolean omniSprint(boolean original, Object entity);
    public static native int scaffoldSlot(int original, Object inventory);
    public static native void sendPre(Object entity);
    public static native float sendYaw(float original, Object entity);
    public static native float sendPitch(float original, Object entity);
    public static native float moveYaw(float original, Object entity);
    public static native float movePitch(float original, Object entity);
    public static native Vec3 look(Vec3 original, Object entity);
    public static native boolean sprint(boolean original);
    public static native boolean stopSprint(boolean original);
    public static native Input input(Input original);

    public static native float tickMspt(float original);
    public static native void releaseUse(Object mode, Object player);
    public static native void packet(Object packet);
    public static native boolean outgoing(Object connection, Object packet, Object listener, boolean flush);
    public static native boolean receive(Object packet, Object listener);

    public static native boolean vanillaCrit(Object target);
    public static native float networkYaw(float original, Object entity);
    public static native float networkPitch(float original, Object entity);
    public static native void position(Object packet);
    public static native float blockSpeedFactor(Entity entity);
    public static native void postTick(Object entity);
    public static native void model(Object entity, Object state, float partial);
    public static native boolean wantsBlockVisual();
    public static native void blockPose(Object entity, Object hand, Object stack, float swing, Object poseObject);

    public static native int blockIntent(Object entity, Object hand, Object stack);
    public static native String friendCommand(String line);
    public static native void worldChange();
    public static native void requestStop();
    public static native void shutdown();
    public static native void cleanupPending();
}
