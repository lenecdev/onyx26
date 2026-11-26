package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.level.block.BedBlock;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.BedPart;
import net.minecraft.world.phys.shapes.CollisionContext;


public class BedBreakerAccess extends FastMineAccess {
    protected BedBreakerAccess() {}
    public static boolean bbBed(Object state) { return ((BlockState)state).getBlock() instanceof BedBlock; }
    public static Object bbOtherHalf(Object state, Object pos) {
        BlockState s=(BlockState)state;
        Direction facing=s.getValue(BedBlock.FACING);
        return ((BlockPos)pos).relative(s.getValue(BedBlock.PART)==BedPart.HEAD ? facing.getOpposite() : facing);
    }
    public static Object bbBounds(Object state, Object pos, Object player) {
        var shape=((BlockState)state).getShape(Minecraft.getInstance().level,(BlockPos)pos,CollisionContext.of((Player)player));
        return (shape.isEmpty() ? net.minecraft.world.phys.shapes.Shapes.block() : shape).bounds().move((BlockPos)pos);
    }
    public static float bbHardness(Object state, Object pos) { return ((BlockState)state).getDestroySpeed(Minecraft.getInstance().level,(BlockPos)pos); }
    public static float bbStrength(Object stack, Object state) { return ((ItemStack)stack).getDestroySpeed((BlockState)state); }
    public static boolean bbPickaxe(Object stack) { return ((ItemStack)stack).is(net.minecraft.tags.ItemTags.PICKAXES); }
    public static boolean bbCanHarvest(Object stack, Object state) { return ((ItemStack)stack).isCorrectToolForDrops((BlockState)state); }
    public static int bbEfficiency(Object stack) {
        var registry=Minecraft.getInstance().level.registryAccess().lookupOrThrow(net.minecraft.core.registries.Registries.ENCHANTMENT);
        return net.minecraft.world.item.enchantment.EnchantmentHelper.getItemEnchantmentLevel(
                registry.getOrThrow(net.minecraft.world.item.enchantment.Enchantments.EFFICIENCY),(ItemStack)stack);
    }
    public static void bbSelect(Object player, int slot) { ((Player)player).getInventory().setSelectedSlot(slot); }
    public static boolean bbMine(Object pos, int face) { return Minecraft.getInstance().gameMode.continueDestroyBlock((BlockPos)pos,Direction.values()[face]); }
    public static void bbStop() { Minecraft.getInstance().gameMode.stopDestroyBlock(); }
    private static java.lang.reflect.Field destroyPos, destroyProgress;

    public static float bbProgress(Object pos) throws ReflectiveOperationException {
        var mode=Minecraft.getInstance().gameMode;
        if(mode==null || !mode.isDestroying())return 0;
        if(destroyPos==null) {
            var progress=net.minecraft.client.multiplayer.MultiPlayerGameMode.class.getDeclaredField("destroyProgress");
            progress.setAccessible(true);
            var at=net.minecraft.client.multiplayer.MultiPlayerGameMode.class.getDeclaredField("destroyBlockPos");
            at.setAccessible(true);
            destroyProgress=progress;destroyPos=at;
        }
        return pos.equals(destroyPos.get(mode)) ? destroyProgress.getFloat(mode) : 0;
    }
    public static Object bbBeds(Object center, int radiusXZ, int radiusY) {
        var level=Minecraft.getInstance().level;
        var c=(BlockPos)center;
        var beds=new java.util.ArrayList<BlockPos>();
        for(BlockPos p:BlockPos.betweenClosed(c.offset(-radiusXZ,-radiusY,-radiusXZ),c.offset(radiusXZ,radiusY,radiusXZ)))
            if(level.hasChunkAt(p) && level.getBlockState(p).getBlock() instanceof BedBlock)beds.add(p.immutable());
        return beds;
    }
    public static Object bbChat(Object packet) {
        if(packet instanceof net.minecraft.network.protocol.game.ClientboundSystemChatPacket p)return p.content().getString();
        return null;
    }
}
