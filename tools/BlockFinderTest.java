import dev.onyx.bridge.BlockFinderAccess;
import java.io.File;
import java.lang.reflect.Modifier;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.world.level.block.Blocks;



public class BlockFinderTest {
    static void check(boolean condition, String message) { if (!condition) throw new AssertionError(message); }
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();
        Bootstrap.bootStrap();

        var snapshot = BlockFinderAccess.class.getMethod("snapshot", double.class, int.class, int.class);
        check(Modifier.isStatic(snapshot.getModifiers()) && snapshot.getReturnType() == double[].class, "snapshot shape");
        var targets = BlockFinderAccess.class.getMethod("setTargets", String[].class);
        check(Modifier.isStatic(targets.getModifiers()) && targets.getReturnType() == int.class, "setTargets shape");
        check(BlockFinderAccess.FOUND == 32, "FOUND matches ONYX_BLOCK_FOUND");

        var folder = new File(new File(BlockFinderAccess.class.getProtectionDomain().getCodeSource().getLocation().toURI()),
                              "dev/onyx/bridge");
        var companions = folder.list((dir, name) -> name.startsWith("BlockFinderAccess$"));
        check(companions == null || companions.length == 0, "BlockFinderAccess compiled to nested classes");


        int wanted = BlockFinderAccess.setTargets(new String[] {
            "minecraft:diamond_ore", "minecraft:not_a_block", "Bad Id!", "minecraft:air",
            "minecraft:ancient_debris", "minecraft:diamond_ore", null, "minecraft:cave_air", "minecraft:chest"});
        check(wanted == 3, "three real blocks wanted, got " + wanted);
        check(BlockFinderAccess.indexOf(Blocks.DIAMOND_ORE.defaultBlockState()) == 0, "diamond ore is entry 0");
        check(BlockFinderAccess.indexOf(Blocks.ANCIENT_DEBRIS.defaultBlockState()) == 4, "ancient debris is entry 4");
        check(BlockFinderAccess.indexOf(Blocks.CHEST.defaultBlockState()) == 8, "chest is entry 8");
        check(BlockFinderAccess.indexOf(Blocks.STONE.defaultBlockState()) == -1, "stone not wanted");
        check(BlockFinderAccess.indexOf(Blocks.AIR.defaultBlockState()) == -1, "air never wanted");
        check(BlockFinderAccess.indexOf("not a state") == -1, "a non-state is not wanted");

        var facing = Blocks.CHEST.defaultBlockState().setValue(
            net.minecraft.world.level.block.ChestBlock.FACING, net.minecraft.core.Direction.EAST);
        check(BlockFinderAccess.indexOf(facing) == 8, "a turned chest is still entry 8");
        check(BlockFinderAccess.setTargets(new String[0]) == 0 && BlockFinderAccess.setTargets(null) == 0, "empty lists");
        check(BlockFinderAccess.indexOf(Blocks.DIAMOND_ORE.defaultBlockState()) == -1, "a cleared list wants nothing");

        check(BlockFinderAccess.snapshot(64, 100, 0) == null, "no client, no snapshot");
        System.out.println("PASS: BlockESP adapter resolves registry IDs to list indices");
    }
}
