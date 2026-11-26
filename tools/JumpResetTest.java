import dev.onyx.bridge.GameAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.phys.Vec3;

public class JumpResetTest {
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();

        var unsafeClass=Class.forName("sun.misc.Unsafe");
        var singleton=unsafeClass.getDeclaredField("theUnsafe");singleton.setAccessible(true);
        var player=(LocalPlayer)unsafeClass.getMethod("allocateInstance",Class.class)
            .invoke(singleton.get(null),LocalPlayer.class);
        var cooldown=LivingEntity.class.getDeclaredField("noJumpDelay");cooldown.setAccessible(true);
        var motion=new Vec3(.2,.42,-.1);player.setDeltaMovement(motion);
        for(int delay=0;delay<=8;++delay) {
            cooldown.setInt(player,10);
            GameAccess.jumpResetDelay(player,delay+1);
            if(cooldown.getInt(player)!=delay+1)throw new AssertionError("Source cooldown cap");
        }
        for(int remaining=0;remaining<=4;++remaining) {
            cooldown.setInt(player,remaining);GameAccess.jumpResetDelay(player,4);
            if(cooldown.getInt(player)!=remaining)throw new AssertionError("Cooldown was extended");
        }
        if(player.getDeltaMovement()!=motion)throw new AssertionError("Motion changed");
        cooldown.setInt(player,10);GameAccess.nodelayJump(player);
        if(cooldown.getInt(player)!=0)throw new AssertionError("Existing NoDelay changed");
        System.out.println("PASS: real Minecraft jump cooldown adapter, shorter-delay preservation and unchanged motion");
    }
}
