import java.util.*;


public final class BedBreakerFixture {
    static final Object PLAYER=new Object(), WORLD=new Object(), ENEMY=new Object();
    public static long now;
    public static boolean enemy, screen, bed=true;
    public static int slot, serverSlot, mines, stops;
    public static String events="";
    public static boolean enabled() {return true;}
    public static boolean sameThread() {return true;}
    public static Object player() {return PLAYER;}
    public static Object world() {return WORLD;}
    public static Object mode() {return WORLD;}
    public static Object connection() {return WORLD;}
    public static boolean screenOpen() {return screen;}
    public static boolean alive(Object p) {return true;}
    public static boolean spectator(Object p) {return false;}
    public static long nanoTime() {return now;}
    public static int hurtTime(Object p) {return 0;}
    public static Object scPos(int x,int y,int z) {return new int[]{x,y,z};}
    public static int scX(Object p) {return ((int[])p)[0];}
    public static int scY(Object p) {return ((int[])p)[1];}
    public static int scZ(Object p) {return ((int[])p)[2];}
    public static Object scState(Object p) {return p;}
    public static boolean scLoaded(Object p) {return true;}
    public static boolean bbBed(Object p) {return bed && scX(p)==2 && scY(p)==0 && (scZ(p)==0 || scZ(p)==1);}
    public static boolean scAir(Object p) {return !bbBed(p);}
    public static boolean scReplaceable(Object p) {return scAir(p);}
    public static Object bbOtherHalf(Object s,Object p) {return scPos(2,0,1-scZ(p));}
    public static Object bbBeds(Object p,int x,int y) {return bed?List.of(scPos(2,0,0),scPos(2,0,1)):List.of();}
    public static Object bbBounds(Object s,Object p,Object player) {return new double[]{scX(p),scY(p),scZ(p),scX(p)+1,scY(p)+0.5625,scZ(p)+1};}
    public static Object scInventory(Object p) {return p;}
    public static int scRealSelected(Object p) {return slot;}
    public static Object scStack(Object p,int slot) {return slot;}
    public static float bbStrength(Object stack,Object state) {return (int)stack==2?5:1;}
    public static boolean bbPickaxe(Object stack) {return (int)stack==2;}
    public static boolean bbCanHarvest(Object stack,Object state) {return true;}
    public static int bbEfficiency(Object stack) {return 0;}
    public static float bbHardness(Object s,Object p) {return .2f;}
    public static void bbSelect(Object p,int value) {slot=value;events+="select"+value+",";}
    public static void scSyncSlot() {serverSlot=slot;events+="sync"+slot+",";}
    public static float bbProgress(Object pos) {return 0;}
    public static boolean bbMine(Object p,int face) {scSyncSlot();++mines;events+="mine,";return true;}
    public static void bbStop() {++stops;events+="stop,";}
    public static Object mainHand() {return PLAYER;}
    public static void swing(Object p,Object h) {events+="swing,";}
    public static void scSwingPacket(Object h) {events+="packetSwing,";}
    public static Object bbChat(Object p) {return p instanceof String?p:null;}
    public static Object iterator(Object v) {return ((Iterable<?>)v).iterator();}
    public static boolean hasNext(Object v) {return ((Iterator<?>)v).hasNext();}
    public static Object next(Object v) {return ((Iterator<?>)v).next();}
    public static Object position(Object p) {return vec(0,0,0);}
    public static Object eyes(Object p) {return vec(0,1.6,0);}
    public static Object vec(double x,double y,double z) {return new double[]{x,y,z};}
    public static double vx(Object p) {return ((double[])p)[0];}
    public static double vy(Object p) {return ((double[])p)[1];}
    public static double vz(Object p) {return ((double[])p)[2];}
    public static double minX(Object b) {return ((double[])b)[0];}
    public static double minY(Object b) {return ((double[])b)[1];}
    public static double minZ(Object b) {return ((double[])b)[2];}
    public static double maxX(Object b) {return ((double[])b)[3];}
    public static double maxY(Object b) {return ((double[])b)[4];}
    public static double maxZ(Object b) {return ((double[])b)[5];}
    public static double sizeX(Object b) {return maxX(b)-minX(b);}
    public static double sizeY(Object b) {return maxY(b)-minY(b);}
    public static double sizeZ(Object b) {return maxZ(b)-minZ(b);}
    public static Object box(Object e) {return new double[]{1,0,0,2,2,1};}
    public static Object deflate(Object b,double d) {return new double[]{minX(b)+d,minY(b)+d,minZ(b)+d,maxX(b)-d,maxY(b)-d,maxZ(b)-d};}
    public static boolean contains(Object b,Object v) {return vx(v)>=minX(b)&&vx(v)<=maxX(b)&&vy(v)>=minY(b)&&vy(v)<=maxY(b)&&vz(v)>=minZ(b)&&vz(v)<=maxZ(b);}
    public static Object center(Object b) {return vec((minX(b)+maxX(b))/2,(minY(b)+maxY(b))/2,(minZ(b)+maxZ(b))/2);}
    public static Object subtract(Object a,Object b) {return vec(vx(a)-vx(b),vy(a)-vy(b),vz(a)-vz(b));}
    public static double lengthSquared(Object v) {return vx(v)*vx(v)+vy(v)*vy(v)+vz(v)*vz(v);}
    public static double distanceSquared(Object a,Object b) {return lengthSquared(subtract(a,b));}
    public static double boxDistance(Object b,Object v) {return distanceSquared(v,vec(Math.clamp(vx(v),minX(b),maxX(b)),Math.clamp(vy(v),minY(b),maxY(b)),Math.clamp(vz(v),minZ(b),maxZ(b))));}
    public static Object blockHit(Object a,Object b,Object c,Object d,Object p) {return null;}
    public static Object outline() {return WORLD;}
    public static Object noFluid() {return WORLD;}
    public static Object entities() {return enemy?List.of(ENEMY):List.of();}
    public static boolean living(Object e) {return true;}
    public static boolean armorStand(Object e) {return false;}
    public static boolean attackable(Object e) {return true;}
    public static boolean isPlayer(Object e) {return false;}
    public static boolean animal(Object e) {return false;}
    public static boolean mob(Object e) {return true;}
    public static boolean sight(Object p,Object e) {return true;}
    public static boolean using(Object p) {return false;}
    public static boolean useDown() {return false;}
    public static int id(Object e) {return 2;}
    public static double atan2(double y,double x) {return Math.atan2(y,x);}
}
