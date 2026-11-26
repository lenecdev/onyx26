package dev.onyx.bridge;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.multiplayer.MultiPlayerGameMode;
import net.minecraft.client.renderer.GameRenderer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.phys.shapes.VoxelShape;
import net.minecraft.world.level.block.state.BlockState;
import org.joml.Matrix4f;












public final class BlockOverlayAccess {
    private BlockOverlayAccess() {}




    private static int hiddenFaces(ClientLevel level,BlockPos pos,AABB box) {
        var directions=new net.minecraft.core.Direction[]{net.minecraft.core.Direction.EAST,net.minecraft.core.Direction.WEST,
            net.minecraft.core.Direction.UP,net.minecraft.core.Direction.DOWN,net.minecraft.core.Direction.SOUTH,net.minecraft.core.Direction.NORTH};
        int hidden=0;
        for(int face=0;face<6;face++) {
            BlockPos neighbour=pos.relative(directions[face]);
            var shape=level.getBlockState(neighbour).getShape(level,neighbour);
            if(shape.isEmpty())continue;
            for(AABB local:shape.toAabbs()) {
            AABB b=local.move(neighbour);
            double[] lo={box.minX,box.minY,box.minZ},hi={box.maxX,box.maxY,box.maxZ};
            double[] nlo={b.minX,b.minY,b.minZ},nhi={b.maxX,b.maxY,b.maxZ};
            int axis=face/2,u=(axis+1)%3,v=(axis+2)%3;
            double plane=face%2==0?hi[axis]:lo[axis];
            if(nlo[axis]<=plane+1e-5 && nhi[axis]>=plane-1e-5
                && nlo[u]<=lo[u]+1e-5 && nhi[u]>=hi[u]-1e-5 && nlo[v]<=lo[v]+1e-5 && nhi[v]>=hi[v]-1e-5)
                hidden|=1<<face;
            }
        }
        return hidden;
    }
    public static final int LENGTH = 51;

    private static Field renderOutline, destroyPos, destroyProgress;
    private static Method shouldRender;
    private static boolean resolved, broken;

    private static boolean resolve() {
        if (resolved) return !broken;
        resolved = true;
        try {
            renderOutline = GameRenderer.class.getDeclaredField("renderBlockOutline");
            renderOutline.setAccessible(true);
            shouldRender = GameRenderer.class.getDeclaredMethod("shouldRenderBlockOutline");
            shouldRender.setAccessible(true);
            destroyPos = MultiPlayerGameMode.class.getDeclaredField("destroyBlockPos");
            destroyPos.setAccessible(true);
            destroyProgress = MultiPlayerGameMode.class.getDeclaredField("destroyProgress");
            destroyProgress.setAccessible(true);
        } catch (ReflectiveOperationException | RuntimeException failure) {
            broken = true;
        }
        return !broken;
    }




    public static double[] snapshot(boolean hideVanilla) throws ReflectiveOperationException {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread() || !resolve()) return null;
        GameRenderer renderer = client.gameRenderer;
        if (renderer == null) return null;



        renderOutline.setBoolean(renderer, true);
        boolean wanted;
        try {
            wanted = (Boolean) shouldRender.invoke(renderer);
        } finally {
            renderOutline.setBoolean(renderer, !hideVanilla);
        }
        ClientLevel level = client.level;
        if (level == null) return null;
        Camera camera = renderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        double[] out = new double[LENGTH];
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        for (int i = 0; i < 16; i++) out[i] = cells[i];
        Vec3 eye = camera.position();
        out[16] = eye.x; out[17] = eye.y; out[18] = eye.z;
        out[27] = -1;
        for (int i = 29; i < 47; i++) out[i] = Double.NaN;



        boolean scaffolding = ScaffoldAccess.showing;
        if (scaffolding) {
            out[28] = 1;
            int trail = Math.min(ScaffoldAccess.trailCount, ScaffoldAccess.TRAIL);
            for (int i = 0; i < trail; i++) {
                BlockPos placed = new BlockPos(ScaffoldAccess.trailX[i], ScaffoldAccess.trailY[i],
                                               ScaffoldAccess.trailZ[i]);
                BlockState laid = level.getBlockState(placed);


                if (laid.isAir()) continue;
                VoxelShape outline = laid.getShape(level, placed);
                AABB bounds = outline.isEmpty() ? new AABB(placed) : outline.bounds().move(placed);
                out[48+i]=hiddenFaces(level,placed,bounds);
                int at = 29 + i * 6;
                out[at] = bounds.minX; out[at + 1] = bounds.minY; out[at + 2] = bounds.minZ;
                out[at + 3] = bounds.maxX; out[at + 4] = bounds.maxY; out[at + 5] = bounds.maxZ;
            }
        }
        if (!wanted && !scaffolding) return out;
        MultiPlayerGameMode mode = client.gameMode;
        BlockPos pos = scaffolding
            ? new BlockPos(ScaffoldAccess.showX, ScaffoldAccess.showY, ScaffoldAccess.showZ)
            : mode != null && mode.isDestroying() ? (BlockPos) destroyPos.get(mode) : null;
        HitResult hit = client.hitResult;
        if (pos == null) {
            if (!(hit instanceof BlockHitResult block) || hit.getType() != HitResult.Type.BLOCK) return out;
            pos = block.getBlockPos();
        }
        BlockState state = level.getBlockState(pos);
        if (!level.getWorldBorder().isWithinBounds(pos)) return out;
        AABB box;
        if (scaffolding && state.isAir()) {

            box = new AABB(pos);
        } else {
            if (state.isAir()) return out;
            VoxelShape shape = state.getShape(level, pos);
            if (shape.isEmpty()) {
                if (!scaffolding) return out;
                box = new AABB(pos);
            } else {
                box = shape.bounds().move(pos);
            }
        }
        if(scaffolding)out[47]=hiddenFaces(level,pos,box);
        out[19] = 1;
        out[20] = box.minX; out[21] = box.minY; out[22] = box.minZ;
        out[23] = box.maxX; out[24] = box.maxY; out[25] = box.maxZ;
        long packed = pos.asLong();
        out[26] = (int) (packed ^ (packed >>> 32));
        if (!scaffolding && mode != null && mode.isDestroying() && pos.equals(destroyPos.get(mode)))
            out[27] = Math.max(0, Math.min(1, destroyProgress.getFloat(mode)));
        return out;
    }


    public static void release() {
        Minecraft client = Minecraft.getInstance();
        if (client == null || client.gameRenderer == null) return;
        client.gameRenderer.setRenderBlockOutline(true);
    }
}
