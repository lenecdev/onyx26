import java.util.*;


public final class LagFixture {

    public static final class Ent {
        public int id; public double x, y, z; public float yaw, pitch;
        public boolean alive=true, player=true; public int hurtTime;
    }

    public static final class Pkt {
        final String kind; public int id; public double[] pos; public boolean abs;
        Pkt(String kind) { this.kind=kind; }
    }
    public static Pkt pkt(String kind) { return new Pkt(kind); }
    public static Pkt move(int id,double x,double y,double z,boolean abs) {
        Pkt p=new Pkt("entitymove"); p.id=id; p.pos=new double[]{x,y,z}; p.abs=abs; return p;
    }

    public static final Ent PLAYER=new Ent(), ENEMY=new Ent();
    static { PLAYER.id=1; ENEMY.id=7; ENEMY.x=3.5; }
    public static boolean enemyPresent;
    public static final Object WORLD=new Object(), CONN=new Object();
    public static long now;
    public static boolean single, screen, mayfly, adventure;
    public static int itemKind;
    public static String events="";

    private static Ent ent(Object e) { return (Ent)e; }
    private static Pkt pkt(Object p) { return (Pkt)p; }
    private static boolean kind(Object p,String k) { return p instanceof Pkt && pkt(p).kind.equals(k); }

    public static boolean sameThread() { return true; }
    public static Object player() { return PLAYER; }
    public static Object world() { return WORLD; }
    public static Object connection() { return CONN; }
    public static boolean gameListener(Object l) { return l==CONN; }
    public static long nanoTime() { return now; }
    public static boolean screenOpen() { return screen; }
    public static int hurtTime(Object e) { return ent(e).hurtTime; }
    public static boolean alive(Object e) { return ent(e).alive; }
    public static boolean isPlayer(Object e) { return ent(e).player; }
    public static int id(Object e) { return ent(e).id; }
    public static float yaw(Object e) { return ent(e).yaw; }
    public static float pitch(Object e) { return ent(e).pitch; }
    public static Object position(Object e) { return new double[]{ent(e).x,ent(e).y,ent(e).z}; }
    public static Object eyes(Object e) { return new double[]{ent(e).x,ent(e).y+1.62,ent(e).z}; }
    public static Object box(Object e) { Ent t=ent(e); return new double[]{t.x-.3,t.y,t.z-.3,t.x+.3,t.y+1.8,t.z+.3}; }
    public static double vx(Object v) { return ((double[])v)[0]; }
    public static double vy(Object v) { return ((double[])v)[1]; }
    public static double vz(Object v) { return ((double[])v)[2]; }
    public static double minX(Object b) { return ((double[])b)[0]; }
    public static double minY(Object b) { return ((double[])b)[1]; }
    public static double minZ(Object b) { return ((double[])b)[2]; }
    public static double maxX(Object b) { return ((double[])b)[3]; }
    public static double maxY(Object b) { return ((double[])b)[4]; }
    public static double maxZ(Object b) { return ((double[])b)[5]; }
    public static Object entities() {
        List<Object> out=new ArrayList<>();
        out.add(PLAYER);
        if (enemyPresent) out.add(ENEMY);
        return out;
    }
    public static Object iterator(Object it) { return ((Iterable<?>)it).iterator(); }
    public static boolean hasNext(Object it) { return ((Iterator<?>)it).hasNext(); }
    public static Object next(Object it) { return ((Iterator<?>)it).next(); }


    public static void replayPacket(Object p,Object l) { events+="replay:"+pkt(p).kind+","; }


    public static boolean motionPacket(Object p) { return kind(p,"motion"); }
    public static int motionId(Object p) { return pkt(p).id; }
    public static boolean positionPacket(Object p) { return kind(p,"position"); }
    public static boolean terminalPacket(Object p) { return kind(p,"terminal"); }
    public static boolean lgChat(Object p) { return kind(p,"chat"); }
    public static boolean lgHealth(Object p) { return kind(p,"health"); }
    public static boolean lgEntityLook(Object p) { return kind(p,"look"); }
    public static boolean lgEntityStatus(Object p) { return kind(p,"status"); }
    public static boolean lgBlockChange(Object p) { return kind(p,"block"); }
    public static boolean lgSound(Object p) { return kind(p,"sound"); }
    public static boolean lgParticle(Object p) { return kind(p,"particle"); }
    public static boolean lgScoreboard(Object p) { return kind(p,"score"); }
    public static int lgMoveId(Object p) { return kind(p,"entitymove") ? pkt(p).id : -1; }
    public static Object lgMovePos(Object p) { return kind(p,"entitymove") ? pkt(p).pos : null; }
    public static boolean lgMoveAbsolute(Object p) { return pkt(p).abs; }


    public static boolean lgSingleplayer() { return single; }
    public static boolean lgOwnScreen() { return false; }
    public static boolean lgMayfly(Object p) { return mayfly; }
    public static boolean lgAdventure(Object p) { return adventure; }
    public static float lgPickRadius(Object e) { return 0.1f; }
    public static int lgItemKind(Object p) { return itemKind; }
}
