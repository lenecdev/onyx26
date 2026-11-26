package dev.onyx.bridge;

import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.tags.BlockTags;
import net.minecraft.tags.FluidTags;
import net.minecraft.util.Mth;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.block.BedBlock;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.PointedDripstoneBlock;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.SpeleothemThickness;
import net.minecraft.world.phys.AABB;



public class MovementAccess extends StasisAccess {
    protected MovementAccess() {}




    static boolean cushion(BlockState state) {
        return state.getFluidState().is(FluidTags.WATER) || state.is(BlockTags.FALL_DAMAGE_RESETTING)
            || state.is(Blocks.POWDER_SNOW) || state.is(Blocks.BUBBLE_COLUMN);
    }


    public static double[] fallSurface(Object raw) {
        var state = (BlockState) raw;
        if (cushion(state)) return new double[] {-1, 0};
        if (state.is(Blocks.SLIME_BLOCK)) return new double[] {0, 0};
        if (state.is(Blocks.HAY_BLOCK) || state.is(Blocks.HONEY_BLOCK)) return new double[] {.2, 0};
        if (state.getBlock() instanceof BedBlock) return new double[] {.5, 0};
        if (state.getBlock() instanceof PointedDripstoneBlock
                && state.getValue(PointedDripstoneBlock.TIP_DIRECTION) == Direction.UP
                && state.getValue(PointedDripstoneBlock.THICKNESS) == SpeleothemThickness.TIP)
            return new double[] {2, 2.5};
        return new double[] {1, 0};
    }


    static boolean hazard(BlockState state) {
        return state.getFluidState().is(FluidTags.LAVA) || state.is(BlockTags.FIRE);
    }

    public static int swCellKind(Object state) {
        var s = (BlockState) state;
        return hazard(s) ? 2 : cushion(s) ? 1 : 0;
    }





    public static Object swCells(Object player, double radius, double down, double up) {
        var p = (Entity) player;
        var level = p.level();
        var box = p.getBoundingBox();
        int x0 = Mth.floor(box.minX - radius), x1 = Mth.floor(box.maxX + radius);
        int z0 = Mth.floor(box.minZ - radius), z1 = Mth.floor(box.maxZ + radius);
        int y0 = Math.max(level.getMinY(), Mth.floor(box.minY - down)), y1 = Math.min(level.getMaxY(), Mth.floor(box.minY + up));
        if (!level.hasChunksAt(x0, z0, x1, z1)) return null;
        var out = new double[7 * 64];
        int n = 0;
        var pos = new BlockPos.MutableBlockPos();
        for (int x = x0; x <= x1; ++x)
            for (int z = z0; z <= z1; ++z)
                for (int y = y0; y <= y1; ++y) {
                    var state = level.getBlockState(pos.set(x, y, z));
                    if (state.isAir()) continue;
                    final int kind = swCellKind(state);
                    if (kind == 0) continue;
                    double top = 1;
                    var fluid = state.getFluidState();
                    if (!fluid.isEmpty() && !state.is(BlockTags.FALL_DAMAGE_RESETTING) && !state.is(BlockTags.FIRE))
                        top = fluid.getHeight(level, pos);
                    if (top <= 0) continue;
                    if (n + 7 > out.length) {
                        if (out.length >= 7 * 16384) return java.util.Arrays.copyOf(out, n);
                        out = java.util.Arrays.copyOf(out, out.length * 2);
                    }
                    out[n++] = x; out[n++] = y; out[n++] = z;
                    out[n++] = x + 1; out[n++] = y + top; out[n++] = z + 1; out[n++] = kind;
                }
        return java.util.Arrays.copyOf(out, n);
    }





    public static boolean swEdgeFall(Object player, double dx, double dz, double depth) {
        var p = (Player) player;
        var level = p.level();
        var b = p.getBoundingBox();
        double minX = b.minX + 1e-7 + dx, maxX = b.maxX - 1e-7 + dx, minZ = b.minZ + 1e-7 + dz, maxZ = b.maxZ - 1e-7 + dz;
        final boolean deep = level.noCollision(p, new AABB(minX, b.minY - depth - 1e-7, minZ, maxX, b.minY, maxZ));

        int x0 = Mth.floor(minX), x1 = Mth.floor(maxX), z0 = Mth.floor(minZ), z1 = Mth.floor(maxZ);
        int bottom = Math.max(level.getMinY(), Mth.floor(b.minY - 32));
        var pos = new BlockPos.MutableBlockPos();
        for (int y = Mth.floor(b.minY - 1e-7); y >= bottom; --y) {
            boolean solid = false, soft = false;
            for (int x = x0; x <= x1; ++x)
                for (int z = z0; z <= z1; ++z) {
                    var state = level.getBlockState(pos.set(x, y, z));
                    if (state.isAir()) continue;
                    if (hazard(state)) return true;
                    if (cushion(state)) soft = true;
                    else if (!state.getCollisionShape(level, pos).isEmpty()) solid = true;
                }
            if (soft) return false;
            if (solid) return deep;
        }
        return true;
    }




    public static Object nfLanding(Object player, double x, double y, double z) {
        var p = (Entity) player;
        var level = p.level();
        var pos = BlockPos.containing(x, y - .2, z);
        var state = level.getBlockState(pos);
        if (!state.getCollisionShape(level, pos).isEmpty() || cushion(state)) return fallSurface(state);
        double half = p.getBbWidth() / 2;
        double[] worst = {1, 0};
        boolean found = false;
        for (int bx = Mth.floor(x - half); bx <= Mth.floor(x + half); ++bx)
            for (int bz = Mth.floor(z - half); bz <= Mth.floor(z + half); ++bz) {
                var cell = new BlockPos(bx, pos.getY(), bz);
                var under = level.getBlockState(cell);
                if (under.getCollisionShape(level, cell).isEmpty() && !cushion(under)) continue;
                double[] surface = fallSurface(under);
                if (!found || surface[0] * 2 + surface[1] > worst[0] * 2 + worst[1]) worst = surface;
                found = true;
            }
        return worst;
    }


    public static int nsStuckKind(Object state) {
        var s = (BlockState) state;
        return s.is(Blocks.COBWEB) ? 1 : s.is(Blocks.SWEET_BERRY_BUSH) ? 2 : s.is(Blocks.POWDER_SNOW) ? 3 : 0;
    }


    public static int nsSlowBlock(Object player) {
        var p = (Entity) player;
        var level = p.level();
        var feet = level.getBlockState(p.blockPosition());
        var state = feet.is(Blocks.SOUL_SAND) || feet.is(Blocks.HONEY_BLOCK) ? feet
            : level.getBlockState(p.getBlockPosBelowThatAffectsMyMovement());
        return state.is(Blocks.SOUL_SAND) ? 1 : state.is(Blocks.HONEY_BLOCK) ? 2 : 0;
    }
    public static boolean nsOnSlime(Object player) {
        var p = (Entity) player;
        return p.onGround() && p.level().getBlockState(p.getBlockPosBelowThatAffectsMyMovement()).is(Blocks.SLIME_BLOCK);
    }
    public static void nsResetFall(Object player) { ((Entity) player).resetFallDistance(); }
    public static float nsSpeed(Object player) { return ((LivingEntity) player).getSpeed(); }
    public static boolean nsOnGround(Object player) { return ((Entity) player).onGround(); }

    public static boolean nsLocal(Object entity) { return entity instanceof LocalPlayer; }
}
