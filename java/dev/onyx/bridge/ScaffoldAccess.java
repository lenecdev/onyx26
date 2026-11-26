package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.item.BlockItem;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.context.BlockPlaceContext;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.phys.*;
import net.minecraft.world.phys.shapes.CollisionContext;
import java.lang.reflect.Method;



public class ScaffoldAccess {
    protected ScaffoldAccess() {}






    public static volatile boolean showing;
    public static volatile int showX, showY, showZ;
    public static final int TRAIL = 3;
    public static final int[] trailX = new int[TRAIL], trailY = new int[TRAIL], trailZ = new int[TRAIL];
    public static volatile int trailCount;
    public static void scShow(int x,int y,int z) {
        if (showing && (x != showX || y != showY || z != showZ)) {


            int kept = 0;
            int[] xs = new int[TRAIL], ys = new int[TRAIL], zs = new int[TRAIL];
            xs[kept] = showX; ys[kept] = showY; zs[kept] = showZ; kept++;
            for (int i = 0; i < trailCount && kept < TRAIL; i++) {
                boolean arriving = trailX[i] == x && trailY[i] == y && trailZ[i] == z;
                boolean leaving = trailX[i] == showX && trailY[i] == showY && trailZ[i] == showZ;
                if (arriving || leaving) continue;
                xs[kept] = trailX[i]; ys[kept] = trailY[i]; zs[kept] = trailZ[i]; kept++;
            }
            System.arraycopy(xs, 0, trailX, 0, kept);
            System.arraycopy(ys, 0, trailY, 0, kept);
            System.arraycopy(zs, 0, trailZ, 0, kept);
            trailCount = kept;
        }
        showX = x; showY = y; showZ = z; showing = true;
    }
    public static void scHide() {showing = false; trailCount = 0;}
    public static Object scPos(int x,int y,int z) {return new BlockPos(x,y,z);}
    public static int scX(Object p) {return ((BlockPos)p).getX();}
    public static int scY(Object p) {return ((BlockPos)p).getY();}
    public static int scZ(Object p) {return ((BlockPos)p).getZ();}
    public static Object scState(Object p) {return Minecraft.getInstance().level.getBlockState((BlockPos)p);}
    public static boolean scLoaded(Object p) {return Minecraft.getInstance().level.hasChunkAt((BlockPos)p);}
    public static boolean scAir(Object s) {return ((BlockState)s).isAir();}
    public static boolean scReplaceable(Object s) {return ((BlockState)s).canBeReplaced();}
    public static boolean scFluidEmpty(Object s) {return ((BlockState)s).getFluidState().isEmpty();}
    public static boolean scSupport(Object s,Object p) {return ((BlockState)s).isFaceSturdy(Minecraft.getInstance().level,(BlockPos)p,Direction.UP,net.minecraft.world.level.block.SupportType.CENTER);}
    public static Object scCollision(Object s,Object p,Object player) {return ((BlockState)s).getCollisionShape(Minecraft.getInstance().level,(BlockPos)p,CollisionContext.of((Entity)player)).toAabbs();}
    public static Object scOutline(Object s,Object p,Object player) {return ((BlockState)s).getShape(Minecraft.getInstance().level,(BlockPos)p,CollisionContext.of((Entity)player)).toAabbs();}
    public static Object scInventory(Object p) {return ((Player)p).getInventory();}
    public static int scSelected(Object inventory) {return ((Inventory)inventory).getSelectedSlot();}
    public static int scRealSelected(Object inventory) {return ((Inventory)inventory).getSelectedSlot();}
    public static boolean scInfinite(Object player) {return ((Player)player).hasInfiniteMaterials();}
    public static boolean scSwingPacketType(Object packet) {return packet instanceof net.minecraft.network.protocol.game.ServerboundSwingPacket;}
    public static Object scStack(Object inventory,int slot) {return ((Inventory)inventory).getItem(slot);}
    public static int scCount(Object stack) {return ((ItemStack)stack).getCount();}
    public static Object scItem(Object stack) {return ((ItemStack)stack).getItem();}
    public static boolean scBlockItem(Object item) {return item instanceof BlockItem;}
    public static Object scItemBlock(Object item) {return ((BlockItem)item).getBlock();}
    public static Object scDefaultState(Object block) {return ((Block)block).defaultBlockState();}
    public static Object scBlockName(Object block) {return BuiltInRegistries.BLOCK.getKey((Block)block).toString();}
    public static Object scBlockNames() {return BuiltInRegistries.BLOCK.keySet();}
    public static Object scString(Object object) {return object.toString();}
    public static boolean scFalling(Object block) {return block instanceof net.minecraft.world.level.block.FallingBlock;}
    public static boolean scEntityBlock(Object block) {return block instanceof net.minecraft.world.level.block.BaseEntityBlock;}
    public static boolean scStandable(Object state,Object player) {return ((BlockState)state).entityCanStandOnFace(Minecraft.getInstance().level,BlockPos.ZERO,(Entity)player,Direction.UP);}
    public static boolean scSolid(Object state) {return ((BlockState)state).isRedstoneConductor(Minecraft.getInstance().level,BlockPos.ZERO);}
    public static boolean scFull(Object state) {return ((BlockState)state).isCollisionShapeFullBlock(Minecraft.getInstance().level,BlockPos.ZERO);}
    public static float scHardness(Object state) {return ((BlockState)state).getDestroySpeed(Minecraft.getInstance().level,BlockPos.ZERO);}
    public static float scFriction(Object block) {return ((Block)block).getFriction();}
    public static float scSpeed(Object block) {return ((Block)block).getSpeedFactor();}
    public static float scJumpFactor(Object block) {return ((Block)block).getJumpFactor();}
    public static double scReach(Object player) {return ((Player)player).blockInteractionRange();}
    public static boolean scHorizontalCollision(Object p) {return ((Entity)p).horizontalCollision;}
    public static float scJumpPower(Object p) throws Exception {Method m=LivingEntity.class.getDeclaredMethod("getJumpPower");m.setAccessible(true);return (float)m.invoke(p);}
    public static boolean scSpeedEffect(Object p) {return ((LivingEntity)p).hasEffect(net.minecraft.world.effect.MobEffects.SPEED);}
    public static Object scInput(Object p) {return ((LocalPlayer)p).input.keyPresses;}
    public static Object scRawInput() {
        var o=Minecraft.getInstance().options;
        return new net.minecraft.world.entity.player.Input(o.keyUp.isDown(),o.keyDown.isDown(),o.keyLeft.isDown(),
                o.keyRight.isDown(),o.keyJump.isDown(),o.keyShift.isDown(),o.keySprint.isDown());
    }
    public static boolean scInventoryMenu(Object p) {return ((Player)p).containerMenu==((Player)p).inventoryMenu;}
    public static boolean scContainerScreen() {return Minecraft.getInstance().gui.screen() instanceof net.minecraft.client.gui.screens.inventory.AbstractContainerScreen;}
    public static Object scHit(Object point,int face,Object pos) {return new BlockHitResult((Vec3)point,Direction.values()[face],(BlockPos)pos,false);}
    public static Object scHitPos(Object hit) {return ((BlockHitResult)hit).getBlockPos();}
    public static Object scHitPoint(Object hit) {return ((HitResult)hit).getLocation();}
    public static int scHitFace(Object hit) {return ((BlockHitResult)hit).getDirection().ordinal();}
    public static Object scContext(Object player,Object hand,Object stack,Object hit) {return new BlockPlaceContext((Player)player,(InteractionHand)hand,(ItemStack)stack,(BlockHitResult)hit);}
    public static Object scContextPos(Object context) {return ((BlockPlaceContext)context).getClickedPos();}
    public static boolean scContextCanPlace(Object context) {return ((BlockPlaceContext)context).canPlace();}
    public static Object scPlacementMethod() throws Exception {Method m=BlockItem.class.getDeclaredMethod("getPlacementState",BlockPlaceContext.class);m.setAccessible(true);return m;}
    public static Object scCanPlaceMethod() throws Exception {Method m=BlockItem.class.getDeclaredMethod("canPlace",BlockPlaceContext.class,BlockState.class);m.setAccessible(true);return m;}
    public static void scSyncSlot() throws Exception {Method m=net.minecraft.client.multiplayer.MultiPlayerGameMode.class.getDeclaredMethod("ensureHasSentCarriedItem");m.setAccessible(true);m.invoke(Minecraft.getInstance().gameMode);}
    public static void scRefill(Object player,int source,int destination) {
        Player p=(Player)player;
        Minecraft.getInstance().gameMode.handleContainerInput(p.inventoryMenu.containerId,source,destination,net.minecraft.world.inventory.ContainerInput.SWAP,p);
    }
    public static boolean scUseOnPacket(Object p) {return p instanceof net.minecraft.network.protocol.game.ServerboundUseItemOnPacket;}

    public static void scSendHeld(Object connection,Object packet,Object listener,boolean flush) {
        ((net.minecraft.network.Connection)connection).send((net.minecraft.network.protocol.Packet<?>)packet,
                (io.netty.channel.ChannelFutureListener)listener,flush);
    }
    public static void scSendRotation(Object player,float yaw,float pitch) {
        LocalPlayer p=(LocalPlayer)player;
        p.connection.send(new net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.PosRot(p.getX(),p.getY(),p.getZ(),yaw,pitch,p.onGround(),p.horizontalCollision));
    }
    public static void scSwingPacket(Object hand) {Minecraft.getInstance().getConnection().send(new net.minecraft.network.protocol.game.ServerboundSwingPacket((InteractionHand)hand));}
    public static void scClientSwing(Object player,Object hand) {((Player)player).swing((InteractionHand)hand,false);}
    public static Object scCollider() {return net.minecraft.world.level.ClipContext.Block.COLLIDER;}
    public static boolean scForwardImpulse(Object player) {return ((LocalPlayer)player).input.hasForwardImpulse();}
    public static float scForward(Object player) {return ((LocalPlayer)player).input.getMoveVector().y;}
    public static float scSideways(Object player) {return ((LocalPlayer)player).input.getMoveVector().x;}
    public static boolean scUnderwater(Object player) {return ((Player)player).isUnderWater();}
}
