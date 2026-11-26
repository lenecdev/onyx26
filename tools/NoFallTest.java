import dev.onyx.bridge.GameAccess;
import java.lang.reflect.Modifier;
import java.util.List;
import java.util.Map;
import java.util.stream.Stream;
import net.minecraft.SharedConstants;
import net.minecraft.core.Direction;
import net.minecraft.core.Holder;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.server.Bootstrap;
import net.minecraft.tags.BlockTags;
import net.minecraft.tags.FluidTags;
import net.minecraft.tags.TagLoader;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.material.Fluid;
import net.minecraft.world.level.material.Fluids;
import net.minecraft.world.level.block.PointedDripstoneBlock;
import net.minecraft.world.level.block.SlabBlock;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.BlockStateProperties;
import net.minecraft.world.level.block.state.properties.SpeleothemThickness;



public class NoFallTest {
    static void check(boolean condition, String message) { if (!condition) throw new AssertionError(message); }
    static void expect(String name, Class<?> result, Class<?>... parameters) throws Exception {
        var method = GameAccess.class.getMethod(name, parameters);
        check(Modifier.isStatic(method.getModifiers()) && method.getReturnType() == result, name + " has the wrong shape: " + method);
    }
    static void surface(BlockState state, double factor, double extra, String what) {
        double[] s = GameAccess.fallSurface(state);
        check(s.length == 2 && s[0] == factor && s[1] == extra, what + ": " + s[0] + ", " + s[1]);
    }
    static void kind(BlockState state, int expected, String what) {
        check(GameAccess.swCellKind(state) == expected, what + " is kind " + GameAccess.swCellKind(state));
    }
    static List<Holder<Block>> blocks(Block... blocks) { return Stream.of(blocks).<Holder<Block>>map(Block::builtInRegistryHolder).toList(); }
    static List<Holder<Fluid>> fluids(Fluid... fluids) { return Stream.of(fluids).<Holder<Fluid>>map(Fluid::builtInRegistryHolder).toList(); }
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();
        Bootstrap.bootStrap();


        var climbable = blocks(Blocks.LADDER, Blocks.VINE, Blocks.SCAFFOLDING, Blocks.WEEPING_VINES, Blocks.WEEPING_VINES_PLANT,
            Blocks.TWISTING_VINES, Blocks.TWISTING_VINES_PLANT, Blocks.CAVE_VINES, Blocks.CAVE_VINES_PLANT);
        var resetting = new java.util.ArrayList<>(climbable);
        resetting.addAll(blocks(Blocks.SWEET_BERRY_BUSH, Blocks.COBWEB));
        BuiltInRegistries.BLOCK.prepareTagReload(new TagLoader.LoadResult<>(Registries.BLOCK, Map.of(
            BlockTags.CLIMBABLE, climbable, BlockTags.FALL_DAMAGE_RESETTING, resetting,
            BlockTags.FIRE, blocks(Blocks.FIRE, Blocks.SOUL_FIRE)))).apply();
        BuiltInRegistries.FLUID.prepareTagReload(new TagLoader.LoadResult<>(Registries.FLUID, Map.of(
            FluidTags.WATER, fluids(Fluids.WATER, Fluids.FLOWING_WATER),
            FluidTags.LAVA, fluids(Fluids.LAVA, Fluids.FLOWING_LAVA)))).apply();

        expect("swState", Object.class, Object.class);
        expect("swCells", Object.class, Object.class, double.class, double.class, double.class);
        expect("swEdgeFall", boolean.class, Object.class, double.class, double.class, double.class);
        expect("nfLanding", Object.class, Object.class, double.class, double.class, double.class);
        expect("nhWet", boolean.class, Object.class);
        expect("stasisVelocity", void.class, Object.class, double.class, double.class, double.class);
        expect("motion", Object.class, Object.class);
        expect("positionPacket", boolean.class, Object.class);


        kind(Blocks.WATER.defaultBlockState(), 1, "water");
        kind(Blocks.BUBBLE_COLUMN.defaultBlockState(), 1, "a bubble column");
        kind(Blocks.STONE_SLAB.defaultBlockState().setValue(SlabBlock.WATERLOGGED, true), 1, "a waterlogged slab");
        kind(Blocks.COBWEB.defaultBlockState(), 1, "a cobweb");
        kind(Blocks.SWEET_BERRY_BUSH.defaultBlockState(), 1, "a berry bush");
        kind(Blocks.LADDER.defaultBlockState(), 1, "a ladder");
        kind(Blocks.VINE.defaultBlockState(), 1, "a vine");
        kind(Blocks.SCAFFOLDING.defaultBlockState(), 1, "scaffolding");
        kind(Blocks.POWDER_SNOW.defaultBlockState(), 1, "powder snow");
        kind(Blocks.LAVA.defaultBlockState(), 2, "lava");
        kind(Blocks.FIRE.defaultBlockState(), 2, "fire");
        kind(Blocks.SOUL_FIRE.defaultBlockState(), 2, "soul fire");
        kind(Blocks.STONE.defaultBlockState(), 0, "stone");
        kind(Blocks.AIR.defaultBlockState(), 0, "air");
        kind(Blocks.MAGMA_BLOCK.defaultBlockState(), 0, "magma");


        surface(Blocks.STONE.defaultBlockState(), 1, 0, "stone");
        surface(Blocks.HAY_BLOCK.defaultBlockState(), .2, 0, "hay");
        surface(Blocks.HONEY_BLOCK.defaultBlockState(), .2, 0, "honey");
        surface(Blocks.SLIME_BLOCK.defaultBlockState(), 0, 0, "slime");
        surface(Blocks.BED.red().defaultBlockState(), .5, 0, "a bed");
        surface(Blocks.WATER.defaultBlockState(), -1, 0, "water");
        var tip = Blocks.POINTED_DRIPSTONE.defaultBlockState()
            .setValue(PointedDripstoneBlock.TIP_DIRECTION, Direction.UP).setValue(PointedDripstoneBlock.THICKNESS, SpeleothemThickness.TIP);
        surface(tip, 2, 2.5, "a stalagmite tip");
        surface(tip.setValue(PointedDripstoneBlock.TIP_DIRECTION, Direction.DOWN), 1, 0, "a stalactite tip");
        surface(tip.setValue(PointedDripstoneBlock.THICKNESS, SpeleothemThickness.BASE), 1, 0, "a stalagmite base");
        check(BlockStateProperties.WATERLOGGED != null, "properties");
        System.out.println("PASS: NoFall and SafeWalk block classification and adapter shapes");
    }
}
