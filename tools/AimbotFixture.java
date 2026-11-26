public final class AimbotFixture {
    static final Object PLAYER=new Object(), WORLD=new Object(), SECOND=new Object();
    public static int projectileItem=0, sampleTick=1, targetId=2;
    public static boolean useHeld, pearlTop;
    public static boolean useDown() {return useHeld;}
    public static double shotSpeed=1.5;
    public static boolean shotReady=true;
    public static int tickCount(Object p) {return sampleTick;}
    public static Object projectileStackUsed(Object p,Object hand) {return PLAYER;}
    public static boolean projectileBlocked, screen, hasTarget, partialCover, secondTarget, primaryBlocked;
    public static Object entities() {return hasTarget?(secondTarget?java.util.List.of(SECOND,WORLD):java.util.List.of(WORLD)):java.util.List.of();}
    public static Object iterator(Object v) {return ((Iterable<?>)v).iterator();}
    public static boolean hasNext(Object v) {return ((java.util.Iterator<?>)v).hasNext();}
    public static Object next(Object v) {return ((java.util.Iterator<?>)v).next();}
    public static boolean living(Object e) {return true;}
    public static boolean alive(Object e) {return true;}
    public static boolean armorStand(Object e) {return false;}
    public static boolean attackable(Object e) {return true;}
    public static boolean isPlayer(Object e) {return false;}
    public static boolean animal(Object e) {return false;}
    public static boolean mob(Object e) {return true;}
    public static boolean ground(Object e) {return true;}
    public static int id(Object e) {return e==SECOND?99:targetId;}
    public static Object position(Object e) {return e==PLAYER?vec(.3,0,0):vec(0,0,20);}
    public static Object box(Object e) {return e==SECOND?new double[]{1.7,0,19.7,2.3,2,20.3}:new double[]{-.3,0,19.7,.3,2,20.3};}
    public static Object center(Object box) {double[] b=(double[])box;return vec((b[0]+b[3])*.5,1,20);}
    public static double minX(Object b) {return ((double[])b)[0];}
    public static double minY(Object b) {return ((double[])b)[1];}
    public static double minZ(Object b) {return ((double[])b)[2];}
    public static double maxX(Object b) {return ((double[])b)[3];}
    public static double maxY(Object b) {return ((double[])b)[4];}
    public static double maxZ(Object b) {return ((double[])b)[5];}
    public static Object projectileObservedMotion(Object e) {return vec(.2,0,0);}
    public static Object projectilePrediction(Object e,double vx,double vy,double vz,double ax,double az,int ticks) {
        double[] path=new double[(ticks+1)*3];
        for(int i=0;i<=ticks;i++)path[i*3]=vx*i;
        return path;
    }
    public static boolean enabled() {return true;}
    public static boolean sameThread() {return true;}
    public static Object player() {return PLAYER;}
    public static Object mode() {return WORLD;}
    public static Object world() {return WORLD;}
    public static boolean screenOpen() {return screen;}
    public static boolean spectator(Object p) {return false;}
    public static Object projectileProfile(Object p,Object hand) {
        if(projectileItem==12)return new double[]{12,1,0,.95F,2,0,0,1,.1};
        return new double[]{projectileItem,shotSpeed,.03,.99F,1,0,1,shotReady?1:0,0};
    }
    public static Object projectileMotion(Object p) {return vec(0,0,0);}
    public static Object projectilePearlTop(Object p,double range) {return pearlTop?new double[]{0,3,10}:null;}
    public static Object projectilePoint(Object p,double range) {return vec(0,1.6,20);}
    public static boolean projectileClear(Object p,Object v,double ticks,double gravity,double drag,int mode,double acceleration) {
        if(projectileBlocked || (primaryBlocked && Math.abs(((double[])v)[0])<.04))return false;
        if(!partialCover)return true;
        double y=1.5, vy=((double[])v)[1];
        double speed=Math.sqrt(vx(v)*vx(v)+vy*vy+vz(v)*vz(v));
        for(int i=0;i<Math.ceil(ticks);i++) {
            if(mode==1)vy=(vy-gravity)*drag;
            if(mode==2) {double factor=(1+acceleration/speed)*drag;vy*=factor;speed*=factor;}
            y+=vy*Math.min(1,ticks-i);
            if(mode==0)vy=vy*drag-gravity;
        }
        return y>1.8;
    }
    public static Object eyes(Object p) {return vec(0,1.6,0);}
    public static Object vec(double x,double y,double z) {return new double[]{x,y,z};}
    public static double vx(Object v) {return ((double[])v)[0];}
    public static double vy(Object v) {return ((double[])v)[1];}
    public static double vz(Object v) {return ((double[])v)[2];}
    public static float yaw(Object p) {return 0;}
    public static float pitch(Object p) {return 0;}
}
