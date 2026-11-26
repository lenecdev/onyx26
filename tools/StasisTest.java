import dev.onyx.bridge.GameAccess;
import dev.onyx.bridge.StasisAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.Vec3;
import net.minecraft.network.protocol.game.ServerboundMovePlayerPacket;
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.util.HashMap;
import java.util.Objects;

public class StasisTest {
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var unsafeClass=Class.forName("sun.misc.Unsafe");
        var singleton=unsafeClass.getDeclaredField("theUnsafe");singleton.setAccessible(true);
        var player=(LocalPlayer)unsafeClass.getMethod("allocateInstance",Class.class).invoke(singleton.get(null),LocalPlayer.class);
        Field position=Entity.class.getDeclaredField("position");position.setAccessible(true);
        position.set(player,new Vec3(12,70,-3));
        player.setDeltaMovement(.2,-.4,.6);player.setYRot(43);player.setXRot(-17);player.horizontalCollision=true;
        var fields=new HashMap<Field,Object>();
        for(Field field:Entity.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers()) && !field.getName().equals("deltaMovement")) {
            field.setAccessible(true);fields.put(field,field.get(player));
        }
        StasisAccess.stasisVelocity(player,0,0,0);
        if(!player.getDeltaMovement().equals(Vec3.ZERO))throw new AssertionError("Velocity was not cleared");
        GameAccess.stasisVelocity(player,.2,-.4,.6);
        if(!player.getDeltaMovement().equals(new Vec3(.2,-.4,.6)))throw new AssertionError("Velocity was not restored");
        for(var entry:fields.entrySet())if(!Objects.equals(entry.getValue(),entry.getKey().get(player)))
            throw new AssertionError("Stasis changed "+entry.getKey().getName());
        var packet=(ServerboundMovePlayerPacket)GameAccess.stasisLook(player);
        if(!GameAccess.stasisLookOnly(packet) || packet.hasPosition() || !packet.hasRotation()
            || packet.getYRot(0)!=43 || packet.getXRot(0)!=-17 || !packet.horizontalCollision())
            throw new AssertionError("Rotation-only movement packet mismatch");
        if(GameAccess.stasisLookOnly(new ServerboundMovePlayerPacket.Pos(1,2,3,false,false))
            || GameAccess.stasisLookOnly(new ServerboundMovePlayerPacket.PosRot(1,2,3,4,5,false,false)))
            throw new AssertionError("Position packet mistaken for look-only");
        for(var method:GameAccess.class.getMethods())if(java.util.Set.of("stasisHold","stasisRestore","stasisFeather", "stasisCorrection","stasisRedirect","stasisClaim","stasisMotion").contains(method.getName()))
            throw new AssertionError("Old Stasis adapter remains: "+method.getName());
        System.out.println("PASS: real Minecraft Stasis adapters, exact velocity restore, unchanged position/entity state, rotation-only packet and removed old adapters");
    }
}
