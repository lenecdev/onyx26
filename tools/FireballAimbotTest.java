import dev.onyx.bridge.AimbotAccess;
import dev.onyx.bridge.TrajectoryPhysics;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;

public class FireballAimbotTest {
    static void near(double a,double b) {
        if(Math.abs(a-b)>1e-8)throw new AssertionError(a+" != "+b);
    }
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var lookup=net.minecraft.data.registries.VanillaRegistries.createLookup();
        for(var components:net.minecraft.core.registries.BuiltInRegistries.DATA_COMPONENT_INITIALIZERS.build(lookup))
            components.apply();
        var profile=AimbotAccess.class.getDeclaredMethod("projectileStack",LocalPlayer.class,ItemStack.class);
        profile.setAccessible(true);

        double[] fire=(double[])profile.invoke(null,null,new ItemStack(Items.FIRE_CHARGE));
        if(fire.length!=9 || fire[0]!=12 || fire[2]!=0 || fire[4]!=2 || fire[6]!=0 || fire[7]!=1)
            throw new AssertionError("Fire-charge profile is not aimable");
        near(fire[1],TrajectoryPhysics.FIREBALL_SPEED);
        near(fire[3],TrajectoryPhysics.FIREBALL_DRAG);
        near(fire[8],TrajectoryPhysics.FIREBALL_ACCELERATION);
        double[] velocity={fire[1],0,0};double distance=0;
        for(int i=0;i<30;i++) {
            TrajectoryPhysics.before(velocity,(int)fire[4],fire[2],fire[3],fire[8],false);
            distance+=velocity[0];
            near(velocity[1],0);near(velocity[2],0);
            TrajectoryPhysics.after(velocity,(int)fire[4],fire[2],fire[3],false);
        }
        double terminal=fire[8]*fire[3]/(1-fire[3]);
        near(distance,(fire[1]-terminal)*fire[3]*(1-Math.pow(fire[3],30))/(1-fire[3])+30*terminal);
        System.out.println("PASS: fire-charge item recognition and shared accelerating trajectory profile");
    }
}
