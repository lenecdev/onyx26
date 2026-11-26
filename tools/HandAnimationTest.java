import dev.onyx.bridge.HandAttackClock;
public class HandAnimationTest {
    static void near(float actual,float expected) {
        if(Math.abs(actual-expected)>.0001)throw new AssertionError(actual+" != "+expected);
    }
    public static void main(String[] args) {
        var clock=new HandAttackClock();
        clock.sample(0,true,true,2,true,4);
        clock.sample(180_000_000L,true,true,2,true,4);
        near(clock.attack,.2f);near(clock.combo,.4f);
        clock.sample(200_000_000L,true,true,.5f,true,4);
        near(clock.attack,.233333f);near(clock.combo,.666667f);
        clock.sample(220_000_000L,false,false,2,true,4);
        if(clock.attack!=-1)throw new AssertionError("Disabled Attack still animates");
        clock.sample(240_000_000L,false,false,2,true,4);
        near(clock.combo,.2f);
        clock.sample(360_000_000L,false,false,2,true,4);
        if(clock.combo!=-1)throw new AssertionError("Completed combo loops after swinging stops");
        for(int fps:new int[]{30,60,144}) {
            var rate=new HandAttackClock();
            for(int frame=0;frame<=fps;frame++)rate.sample(Math.round(frame*1e9/fps),true,true,1.1f,true,2.2f);
            near(rate.attack,2f/3f);near(rate.combo,1f/3f);
            rate.sample(2_000_000_000L,false,true,1.1f,true,2.2f);
            if(rate.attack!=-1 || rate.combo!=-1)throw new AssertionError("Hidden hand retained stale cycle");
        }
        System.out.println("PASS: continuous independent Hand attack cycles, speeds, stopping and frame rates");
    }
}
