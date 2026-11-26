import dev.onyx.bridge.TrajectoryPhysics;



public final class TrajectoryTest {
    private static void near(double actual, double expected) {
        if (Math.abs(actual-expected)>1e-9) throw new AssertionError(actual+" != "+expected);
    }
    private static double[] flight(int mode, double[] velocity, double gravity, double drag, double acceleration, boolean water, int ticks) {
        double[] p=new double[3];
        for(int tick=0;tick<ticks;tick++) {
            TrajectoryPhysics.before(velocity,mode,gravity,drag,acceleration,water);
            for(int i=0;i<3;i++) p[i]+=velocity[i];
            TrajectoryPhysics.after(velocity,mode,gravity,drag,water);
        }
        return p;
    }
    public static void main(String[] args) throws Exception {
        double[] sampleArc={4,1, 0,0,0, 1,2,0, 2,3,0, 3,2,0};
        for(int i=0;i<4;i++) for(int axis=0;axis<3;axis++)
            near(TrajectoryPhysics.curveSample(sampleArc,0,4,axis,i),sampleArc[2+i*3+axis]);
        for(int i=0;i<3;i++) for(int j=0;j<=100;j++) {
            double v=TrajectoryPhysics.curveSample(sampleArc,0,4,1,i+j/100.0);
            if(v<Math.min(sampleArc[3+i*3],sampleArc[6+i*3])-1e-9 || v>Math.max(sampleArc[3+i*3],sampleArc[6+i*3])+1e-9)
                throw new AssertionError("Curve overshoots physics samples");
        }
        for(int i=1;i<3;i++) {
            double eps=1e-5,center=TrajectoryPhysics.curveSample(sampleArc,0,4,1,i);
            double left=(center-TrajectoryPhysics.curveSample(sampleArc,0,4,1,i-eps))/eps;
            double right=(TrajectoryPhysics.curveSample(sampleArc,0,4,1,i+eps)-center)/eps;
            if(Math.abs(left-right)>1e-3)throw new AssertionError("Curve has a tick-boundary corner");
        }
        near(TrajectoryPhysics.bowSpeed(0,true),0);
        near(TrajectoryPhysics.bowSpeed(2,true),0);
        if(!(TrajectoryPhysics.bowSpeed(3,true)>0))throw new AssertionError("Minimum bow draw");
        near(TrajectoryPhysics.bowSpeed(5,true),.5625);
        near(TrajectoryPhysics.bowSpeed(10,true),1.25);
        near(TrajectoryPhysics.bowSpeed(20,true),3);
        near(TrajectoryPhysics.bowSpeed(40,true),3);
        near(TrajectoryPhysics.bowSpeed(0,false),3);
        if(TrajectoryPhysics.tridentReady(9,true) || !TrajectoryPhysics.tridentReady(10,true)
            || !TrajectoryPhysics.tridentReady(30,true) || TrajectoryPhysics.tridentReady(30,false))
            throw new AssertionError("Trident charge readiness");
        double previous=TrajectoryPhysics.bowSpeed(9,true), current=TrajectoryPhysics.bowSpeed(10,true);
        for(float alpha:new float[]{0,.25F,.5F,.75F,1})
            near(TrajectoryPhysics.bowPreviewSpeed(10,true,alpha),previous+(current-previous)*alpha);
        near(TrajectoryPhysics.bowPreviewSpeed(11,true,0),current);
        near(TrajectoryPhysics.bowPreviewSpeed(0,false,.5F),3);
        near(TrajectoryPhysics.bowPreviewSpeed(2,true,.5F),0);

        double[] shape=new double[9], scratch=new double[9];
        double[] path={2,2, 0,0,0, 10,0,0, 0,0,0};
        TrajectoryPhysics.smoothPath(path,0,shape,scratch,0,true);
        near(path[8],10);
        path=new double[]{2,2, 3,0,0, 3,20,0, 0,0,0};
        TrajectoryPhysics.smoothPath(path,0,shape,scratch,1.0/60,false);
        near(path[2],3);
        if(!(path[8]>3 && path[8]<13 && path[9]>0 && path[9]<20))
            throw new AssertionError("Target switch snapped instead of blending");

        double[][] states={new double[9],new double[9]};
        for(int rate=0;rate<2;rate++) {
            int frames=rate==0?30:144;
            for(int frame=0;frame<frames;frame++) {
                double[] target={2,2, 0,0,0, 10,20,0, 0,0,0};
                TrajectoryPhysics.smoothPath(target,0,states[rate],scratch,1.0/frames,false);
            }
        }
        for(int i=0;i<9;i++)near(states[0][i],states[1][i]);
        path=new double[]{2,1, 100,0,0, 105,0,0, 0,0,0};
        TrajectoryPhysics.smoothPath(path,0,shape,scratch,1,true);
        near(path[8],105);
        double[] handPath={3,2, 0,0,0, 0,0,2, 0,0,5};
        TrajectoryPhysics.handOrigin(handPath,0,.28,-.22,.55);
        near(handPath[2],.28);near(handPath[3],-.22);near(handPath[4],.55);
        near(handPath[8],0);near(handPath[9],0);near(handPath[10],5);
        TrajectoryPhysics.neutralImpact(handPath,0,handPath.length);
        near(handPath[1],1);
        double[] longPath=new double[2+241*3];longPath[0]=241;
        for(int i=0;i<241;i++)longPath[2+i*3+2]=i*3;
        TrajectoryPhysics.smoothPath(longPath,0,new double[97*3],new double[97*3],0,true);
        if(longPath[7]>.1)throw new AssertionError("Long shot has sparse hand lead-in");
        TrajectoryPhysics.handOrigin(longPath,0,.4,-.2,.55);
        near(longPath[2],.4);near(longPath[3],-.2);near(longPath[4],.55);
        near(longPath[2+96*3+2],720);
        for(int i=1;i<4;i++) {
            int at=2+i*3;
            double gap=Math.sqrt(Math.pow(longPath[at]-longPath[at-3],2)
                +Math.pow(longPath[at+1]-longPath[at-2],2)+Math.pow(longPath[at+2]-longPath[at-1],2));
            if(gap>.5)throw new AssertionError("Hand lead-in jumps on long trajectory");
        }

        double[] arc=new double[2+97*3];arc[0]=97;
        for(int i=0;i<97;i++) {
            double t=40*Math.pow(i/96.0,2);
            arc[2+i*3+1]=-.015*t*t;arc[2+i*3+2]=1.5*t;
        }
        TrajectoryPhysics.handOrigin(arc,0,.5,-.2,.55);
        double lastAngle=0;
        for(int i=1;i<97;i++) {
            int a=2+(i-1)*3,b=a+3;
            double angle=Math.atan2(arc[b+1]/arc[b+2]-arc[a+1]/arc[a+2],arc[b]/arc[b+2]-arc[a]/arc[a+2]);
            if(i>1 && Math.abs(Math.atan2(Math.sin(angle-lastAngle),Math.cos(angle-lastAngle)))>.2)
                throw new AssertionError("Projected trajectory has an elbow at segment "+i);
            lastAngle=angle;
        }
        double drag=0.99F;
        double geometric=(1-Math.pow(drag,20))/(1-drag);
        double[] arrow=flight(0,new double[]{3,0,0},0.05,drag,0,false,20);
        near(arrow[0],3*geometric);
        near(arrow[1],-0.05/(1-drag)*(20-geometric));
        double[] pearl=flight(1,new double[]{1.5,0,0},0.03,drag,0,false,20);
        near(pearl[0],1.5*drag*geometric);
        near(pearl[1],-0.03*drag/(1-drag)*(20-drag*geometric));
        double[] wetArrow=flight(0,new double[]{3,0,0},0.05,0.6,0,true,2);
        near(wetArrow[0],2.88); near(wetArrow[1],-0.03);
        double[] wetPearl=flight(1,new double[]{1.5,0,0},0.03,0.8,0,true,1);
        near(wetPearl[0],1.2); near(wetPearl[1],-0.024);
        double[] fireball=flight(2,new double[]{1,0,0},0,0.95,0.1,false,1);
        near(fireball[0],1.045);
        double[] wind=flight(2,new double[]{1.5,0,0},0,1,0,false,80);
        near(wind[0],120); near(wind[1],0);
        double[] rocket=flight(3,new double[]{1.6,0,0},0,1,0,false,20);
        near(rocket[0],32); near(rocket[1],0);
        double[] upright=flight(4,new double[]{0,0.05,0},0,1,0,false,10);
        near(upright[1],2.7);


        Class.forName("dev.onyx.bridge.TrajectoryAccess");
        System.out.println("Trajectory physics and Minecraft accessor checks passed");
    }
}
