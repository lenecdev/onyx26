import dev.onyx.bridge.GameAccess;
import java.util.Optional;
import net.minecraft.SharedConstants;
import net.minecraft.network.protocol.game.ClientboundExplodePacket;
import net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket;
import net.minecraft.server.Bootstrap;
import net.minecraft.world.phys.Vec3;

public final class VelocityPacketTest {
    private static void near(double a,double b) { if(Math.abs(a-b)>1e-12)throw new AssertionError(a+" != "+b); }
    public static void main(String[] args) {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var motion=new ClientboundSetEntityMotionPacket(17,new Vec3(.8,.4,-.6));
        if(GameAccess.velocityPacketKind(motion)!=1 || GameAccess.motionId(motion)!=17)throw new AssertionError();
        near(GameAccess.velocityHorizontal(motion),1);

        var explosion=new ClientboundExplodePacket(new Vec3(1,2,3),4,9,Optional.of(new Vec3(.6,.8,-.8)),null,null,null);
        if(GameAccess.velocityPacketKind(explosion)!=2 || !GameAccess.explosionKnockback(explosion))throw new AssertionError();
        near(GameAccess.velocityHorizontal(explosion),1);
        var empty=new ClientboundExplodePacket(Vec3.ZERO,1,0,Optional.empty(),null,null,null);
        if(GameAccess.explosionKnockback(empty) || GameAccess.velocityHorizontal(empty)!=0)throw new AssertionError();

        Vec3 reduced=(Vec3)GameAccess.counterImpulseScale(new Vec3(.8,.4,-.6),1,.6,1);
        near(reduced.x,.48);near(reduced.y,.4);near(reduced.z,-.36);
        Vec3 doubleHit=(Vec3)GameAccess.counterImpulseScale(new Vec3(.8,.4,-.6),2,.36,1);
        near(doubleHit.x,.288);near(doubleHit.y,.4);near(doubleHit.z,-.216);
        Vec3 clamped=(Vec3)GameAccess.counterImpulseScale(new Vec3(1,2,3),99,2,2);
        near(clamped.x,.07776);near(clamped.y,2);near(clamped.z,3*.07776);
        System.out.println("PASS: real Minecraft velocity classification and configured horizontal residual");
    }
}
