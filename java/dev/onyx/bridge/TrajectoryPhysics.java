package dev.onyx.bridge;





public final class TrajectoryPhysics {
    public static final double FIREBALL_SPEED = 1;
    public static final double FIREBALL_DRAG = .95F;
    public static final double FIREBALL_ACCELERATION = .1;
    private TrajectoryPhysics() {}
    public static double bowSpeed(int ticks, boolean charging) {
        if(!charging)return 3;


        float time=Math.max(0,ticks)/20.0F;
        float power=Math.min(1.0F,(time*time+time*2.0F)/3.0F);
        return power<.1F?0:3*power;
    }
    public static double bowPreviewSpeed(int ticks, boolean charging, float partial) {
        double current=bowSpeed(ticks,charging);
        if(!charging || current==0)return current;
        double previous=bowSpeed(Math.max(0,ticks-1),true);
        return previous+(current-previous)*Math.max(0,Math.min(1,partial));
    }


    private static double tangent(double before,double after) {
        return before*after<=0 ? 0 : 2*before*after/(before+after);
    }
    public static double curveSample(double[] out,int header,int count,int axis,double index) {
        int a=Math.min((int)index,count-1),b=Math.min(a+1,count-1);
        double p=out[header+2+a*3+axis],q=out[header+2+b*3+axis];
        if(a==b)return p;
        double delta=q-p;
        double m=a>0?tangent(p-out[header+2+(a-1)*3+axis],delta):delta;
        double n=b+1<count?tangent(delta,out[header+2+(b+1)*3+axis]-q):delta;
        double t=index-a,t2=t*t,t3=t2*t;
        return (2*t3-3*t2+1)*p+(t3-2*t2+t)*m+(-2*t3+3*t2)*q+(t3-t2)*n;
    }



    public static void smoothPath(double[] out, int header, double[] previous, double[] scratch,
                                  double seconds, boolean reset) {
        int count=(int)out[header], samples=previous.length/3;
        double alpha=reset?1:-Math.expm1(-Math.max(0,seconds)/.065);
        for(int i=0;i<samples;i++) {

            double fraction=(double)i/(samples-1);
            double index=(count-1)*fraction*fraction;
            for(int axis=0;axis<3;axis++) {
                double origin=out[header+2+axis];
                double value=curveSample(out,header,count,axis,index)-origin;
                int j=i*3+axis;
                previous[j]+=(value-previous[j])*alpha;
                scratch[j]=origin+previous[j];
            }
        }
        System.arraycopy(scratch,0,out,header+2,scratch.length);
        out[header]=samples;
    }

    public static void handOrigin(double[] out,int header,double x,double y,double z) {
        int count=(int)out[header];
        if(count<2)return;
        double dx=x-out[header+2],dy=y-out[header+3],dz=z-out[header+4];
        double length=0;
        for(int i=1;i<count;i++) {
            int at=header+2+i*3;
            double sx=out[at]-out[at-3],sy=out[at+1]-out[at-2],sz=out[at+2]-out[at-1];
            length+=Math.sqrt(sx*sx+sy*sy+sz*sz);
        }
        double distance=0, px=out[header+2],py=out[header+3],pz=out[header+4];
        for(int i=0;i<count;i++) {
            int at=header+2+i*3;
            double nx=out[at],ny=out[at+1],nz=out[at+2];
            distance+=Math.sqrt((nx-px)*(nx-px)+(ny-py)*(ny-py)+(nz-pz)*(nz-pz));
            px=nx;py=ny;pz=nz;



            double t=i==count-1?1:Math.min(1,length>1e-9?distance/length:(double)i/(count-1));
            double weight=1-t*t*(3-2*t);
            out[at]+=dx*weight;out[at+1]+=dy*weight;out[at+2]+=dz*weight;
        }
    }
    public static void neutralImpact(double[] out,int begin,int end) {
        for(int header=begin;header<end;header+=2+(int)out[header]*3)
            if(out[header+1]==2)out[header+1]=1;
    }
    public static boolean tridentReady(int ticks,boolean charging) {return charging && ticks>=10;}
    public static void before(double[] v, int mode, double gravity, double drag, double acceleration, boolean water) {
        if (mode == 0 && water) scale(v, drag);
        if (mode == 1) { v[1] -= gravity; scale(v, drag); }
        if (mode == 2) {
            double length = Math.sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
            scale(v, (length > 1e-8 ? 1 + acceleration / length : 1) * drag);
        }
        if (mode == 4) { v[0] *= 1.15; v[2] *= 1.15; v[1] += 0.04; }
        if (mode == 5) v[1] -= gravity;
    }
    public static void after(double[] v, int mode, double gravity, double drag, boolean water) {
        if (mode == 0) { if (!water) scale(v, drag); v[1] -= gravity; }
        if (mode == 5) scale(v, drag);
    }
    private static void scale(double[] v, double factor) { for (int i=0;i<3;i++) v[i] *= factor; }
}
