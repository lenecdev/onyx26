import dev.onyx.bridge.GameAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.MultiPlayerGameMode;

public class FastMineTest {
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();

        var unsafeClass=Class.forName("sun.misc.Unsafe");
        var singleton=unsafeClass.getDeclaredField("theUnsafe");singleton.setAccessible(true);
        var unsafe=singleton.get(null);
        var mode=(MultiPlayerGameMode)unsafeClass.getMethod("allocateInstance",Class.class)
            .invoke(unsafe,MultiPlayerGameMode.class);
        var client=(Minecraft)unsafeClass.getMethod("allocateInstance",Class.class)
            .invoke(unsafe,Minecraft.class);
        var instance=Minecraft.class.getDeclaredField("instance");instance.setAccessible(true);
        instance.set(null,client);
        var gameMode=Minecraft.class.getDeclaredField("gameMode");gameMode.setAccessible(true);
        gameMode.set(client,mode);
        var progress=MultiPlayerGameMode.class.getDeclaredField("destroyProgress");progress.setAccessible(true);
        var delay=MultiPlayerGameMode.class.getDeclaredField("destroyDelay");delay.setAccessible(true);
        progress.setFloat(mode,.2f);delay.setInt(mode,5);
        if(GameAccess.fmProgress()!=.2f)throw new AssertionError("Progress read");
        GameAccess.fmProgress(.9f);
        if(progress.getFloat(mode)!=.9f)throw new AssertionError("Progress write");
        if(GameAccess.fmHitDelay()!=5)throw new AssertionError("Delay read");
        GameAccess.fmHitDelay(1);
        if(delay.getInt(mode)!=1)throw new AssertionError("Delay write");
        var localMode=MultiPlayerGameMode.class.getDeclaredField("localPlayerMode");localMode.setAccessible(true);
        localMode.set(mode,net.minecraft.world.level.GameType.SURVIVAL);
        if(GameAccess.fmCreative())throw new AssertionError("Survival must not read as creative");
        localMode.set(mode,net.minecraft.world.level.GameType.CREATIVE);
        if(!GameAccess.fmCreative())throw new AssertionError("Creative not seen");
        System.out.println("PASS: real Minecraft destroy-progress, hit-delay and game-mode adapters");
    }
}
