package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import java.util.List;
import net.minecraft.core.BlockPos;
import net.minecraft.core.component.DataComponents;
import net.minecraft.tags.FluidTags;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.item.*;
import net.minecraft.world.item.enchantment.EnchantmentHelper;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.phys.*;


public class AimbotAccess extends InventoryAccess {
    private static Object feedbackWorld;
    private static final java.util.Map<Integer,long[]> shots=new java.util.HashMap<>();
    private static final java.util.Set<Integer> seenShots=new java.util.HashSet<>();
    private static final java.util.ArrayDeque<long[]> launches=new java.util.ArrayDeque<>();
    private static int confirmedHits, unconfirmedMisses;
    public static void projectileFeedbackReset() {
        feedbackWorld=null;shots.clear();seenShots.clear();launches.clear();confirmedHits=unconfirmedMisses=0;
    }
    private static boolean feedbackKind(Entity p,int item) {
        return switch(item) {
            case 0 -> p instanceof net.minecraft.world.entity.projectile.throwableitemprojectile.Snowball;
            case 1 -> p instanceof net.minecraft.world.entity.projectile.throwableitemprojectile.ThrownEgg;
            case 3,4 -> p instanceof net.minecraft.world.entity.projectile.arrow.AbstractArrow
                && !(p instanceof net.minecraft.world.entity.projectile.arrow.ThrownTrident);
            case 5 -> p instanceof net.minecraft.world.entity.projectile.FireworkRocketEntity;
            case 6 -> p instanceof net.minecraft.world.entity.projectile.arrow.ThrownTrident;
            case 7 -> p instanceof net.minecraft.world.entity.projectile.throwableitemprojectile.ThrownSplashPotion;
            case 8 -> p instanceof net.minecraft.world.entity.projectile.throwableitemprojectile.ThrownLingeringPotion;
            case 9 -> p instanceof net.minecraft.world.entity.projectile.throwableitemprojectile.ThrownExperienceBottle;
            case 10 -> p instanceof net.minecraft.world.entity.projectile.hurtingprojectile.windcharge.WindCharge;
            case 12 -> p instanceof net.minecraft.world.entity.projectile.hurtingprojectile.Fireball;
            default -> false;
        };
    }
    private static void feedbackScan() {
        var mc=Minecraft.getInstance();
        if(feedbackWorld!=mc.level) {projectileFeedbackReset();feedbackWorld=mc.level;}
        if(mc.level==null || mc.player==null)return;
        long now=System.nanoTime();
        launches.removeIf(l->now-l[0]>2_000_000_000L);
        java.util.Set<Integer> present=new java.util.HashSet<>();
        java.util.Set<long[]> matched=new java.util.HashSet<>();
        for(var entity:mc.level.entitiesForRendering()) {
            if(!(entity instanceof net.minecraft.world.entity.projectile.Projectile p) || p.getOwner()!=mc.player)continue;
            int id=p.getId();present.add(id);
            if(seenShots.add(id) && p.tickCount<=5) {
                for(long[] launch:launches) {
                    int item=(int)launch[1];
                    if(!feedbackKind(p,item) || (matched.contains(launch) && item!=4 && item!=5))continue;
                    shots.put(id,new long[]{now,0,item});matched.add(launch);break;
                }
            }
            long[] shot=shots.get(id);
            if(shot!=null && now-shot[0]>200_000_000L && p.getDeltaMovement().lengthSqr()<1e-8 && shot[1]==0)
                shot[1]=now;
        }
        launches.removeAll(matched);
        seenShots.retainAll(present);
        var it=shots.entrySet().iterator();
        while(it.hasNext()) {
            var entry=it.next();long[] shot=entry.getValue();
            if(!present.contains(entry.getKey()) && shot[1]==0)shot[1]=now;
            if(shot[1]!=0 && now-shot[1]>750_000_000L) {unconfirmedMisses++;it.remove();}
            else if(now-shot[0]>30_000_000_000L)it.remove();
        }
    }
    public static void projectileShot(int item) {
        feedbackScan();
        if(item==2 || item==11)return;
        if(launches.size()>=64)launches.removeFirst();
        launches.addLast(new long[]{System.nanoTime(),item});
    }
    public static void projectileFeedbackPacket(Object packet) {
        if(launches.isEmpty() && shots.isEmpty())return;
        feedbackScan();
        if(packet instanceof net.minecraft.network.protocol.game.ClientboundDamageEventPacket damage
            && shots.remove(damage.sourceDirectId())!=null)confirmedHits++;
    }
    public static Object projectileFeedbackPoll() {
        feedbackScan();
        int[] result={confirmedHits,unconfirmedMisses};confirmedHits=unconfirmedMisses=0;
        return result;
    }
    public static Object projectileHudTarget(int id) {
        var level=net.minecraft.client.Minecraft.getInstance().level;
        var entity=level==null?null:level.getEntity(id);
        return entity!=null && entity.isAlive()?entity:null;
    }


    public static Object projectileProfile(Object object, Object hand) {
        var p=(net.minecraft.client.player.LocalPlayer)object;
        return projectileStack(p,(ItemStack)projectileStackUsed(object,hand));
    }
    public static Object projectileStackUsed(Object object,Object hand) {
        var p=(net.minecraft.client.player.LocalPlayer)object;
        if(hand!=null)return p.getItemInHand((net.minecraft.world.InteractionHand)hand);
        if(p.isUsingItem())return p.getUseItem();
        return projectileStack(p,p.getMainHandItem())!=null?p.getMainHandItem():p.getOffhandItem();
    }
    private static Object projectileStack(net.minecraft.client.player.LocalPlayer p, ItemStack stack) {
        Item item=stack.getItem();
        if(item instanceof FireChargeItem) {

            return new double[]{12,TrajectoryPhysics.FIREBALL_SPEED,0,TrajectoryPhysics.FIREBALL_DRAG,
                2,0,0,1,TrajectoryPhysics.FIREBALL_ACCELERATION};
        }
        boolean charging=p.isUsingItem() && p.getUseItem()==stack;
        boolean ready=true;
        int id; double speed=1.5, gravity=.03, drag=.99F, before=1, offset=0, inherit=1;
        if(item instanceof SnowballItem) id=0;
        else if(item instanceof EggItem) id=1;
        else if(item instanceof EnderpearlItem) id=2;
        else if(item instanceof BowItem) {
            speed=TrajectoryPhysics.bowSpeed(p.getTicksUsingItem(),charging);
            ready=charging && speed>0;
            id=3; gravity=.05; before=0;
        } else if(item instanceof CrossbowItem) {
            var charged=stack.get(DataComponents.CHARGED_PROJECTILES);
            if(charged==null || charged.isEmpty())return null;
            boolean rocket=charged.contains(Items.FIREWORK_ROCKET);
            id=rocket?5:4; speed=rocket?1.6F:3.15F; gravity=rocket?0:.05; before=0; inherit=0;
            if(rocket)drag=1;
        } else if(item instanceof TridentItem) {
            if(EnchantmentHelper.getTridentSpinAttackStrength(stack,p)>0)return null;
            ready=TrajectoryPhysics.tridentReady(p.getTicksUsingItem(),charging);
            id=6; speed=2.5; gravity=.05; before=0;
        } else if(item instanceof SplashPotionItem) { id=7; speed=.5; gravity=.05; offset=-20; }
        else if(item instanceof LingeringPotionItem) { id=8; speed=.5; gravity=.05; offset=-20; }
        else if(item instanceof ExperienceBottleItem) { id=9; speed=.7; gravity=.07; offset=-20; }
        else if(item instanceof WindChargeItem) { id=10; gravity=0; drag=1; inherit=0; }
        else if(item instanceof FishingRodItem) { if(p.fishing!=null)return null; id=11; speed=1.1; drag=.92; before=2; inherit=0; }
        else return null;
        return new double[]{id,speed,gravity,drag,before,offset,inherit,ready?1:0,0};
    }
    public static Object projectileHand(Object packet) {
        return ((net.minecraft.network.protocol.game.ServerboundUseItemPacket)packet).getHand();
    }
    public static Object projectileUse(Object packet, float yaw, float pitch) {
        var p=(net.minecraft.network.protocol.game.ServerboundUseItemPacket)packet;
        return new net.minecraft.network.protocol.game.ServerboundUseItemPacket(p.getHand(),p.getSequence(),yaw,pitch);
    }
    public static boolean projectileRelease(Object packet) {
        return packet instanceof net.minecraft.network.protocol.game.ServerboundPlayerActionPacket p
            && p.getAction()==net.minecraft.network.protocol.game.ServerboundPlayerActionPacket.Action.RELEASE_USE_ITEM;
    }
    public static Object projectileObservedMotion(Object object) {
        Entity e=(Entity)object;


        Vec3 delta=e.position().subtract(e.oldPosition());
        return delta.lengthSqr()>16?Vec3.ZERO:delta;
    }
    public static Object projectilePrediction(Object object,double vx,double vy,double vz,double ax,double az,int ticks) {
        Entity e=(Entity)object;
        var level=Minecraft.getInstance().level;
        AABB box=e.getBoundingBox();
        Vec3 offset=Vec3.ZERO;
        double[] result=new double[(ticks+1)*3];
        boolean ballistic=!e.isNoGravity() && !e.isInWater() && !e.isInLava()
            && !(e instanceof net.minecraft.world.entity.LivingEntity living && living.isFallFlying())
            && !(e instanceof net.minecraft.world.entity.player.Player player && player.getAbilities().flying);
        if(e.onGround())vy=Math.max(0,vy);
        for(int i=1;i<=ticks;i++) {
            vx+=ax; vz+=az; ax*=.5; az*=.5;
            Vec3 wanted=new Vec3(vx,vy,vz);
            Vec3 moved=Entity.collideBoundingBox(e,wanted,box,level,List.of());
            if(Math.abs(moved.x-vx)>1e-6)vx=0;
            if(Math.abs(moved.y-vy)>1e-6)vy=0;
            if(Math.abs(moved.z-vz)>1e-6)vz=0;
            offset=offset.add(moved); box=box.move(moved);
            result[i*3]=offset.x;result[i*3+1]=offset.y;result[i*3+2]=offset.z;
            if(moved.lengthSqr()<1e-12 && Math.abs(vx)+Math.abs(vz)+Math.abs(ax)+Math.abs(az)<1e-9
                && (wanted.y<0 || e.onGround())) {
                for(int j=i+1;j<=ticks;j++) {result[j*3]=offset.x;result[j*3+1]=offset.y;result[j*3+2]=offset.z;}
                break;
            }
            if(ballistic)vy=(vy-e.getGravity())*.98;
        }
        return result;
    }
    public static Object projectilePacketPosition(Object packet) {
        if(packet instanceof net.minecraft.network.protocol.game.ServerboundMovePlayerPacket p && p.hasPosition())
            return new Vec3(p.getX(0),p.getY(0),p.getZ(0));
        return null;
    }
    public static Object projectileMotion(Object object) {
        var p=(net.minecraft.client.player.LocalPlayer)object;


        Vec3 v=p.position().subtract(p.oldPosition());
        if(v.lengthSqr()>16)v=Vec3.ZERO;
        return new Vec3(v.x,p.onGround()?0:v.y,v.z);
    }
    public static Object projectilePoint(Object object, double range) {
        var p=(Entity)object;
        Vec3 start=p.getEyePosition(), end=start.add(p.calculateViewVector(p.getXRot(),p.getYRot()).scale(range));
        var hit=Minecraft.getInstance().level.clipIncludingBorder(new ClipContext(start,end,ClipContext.Block.COLLIDER,ClipContext.Fluid.NONE,p));
        Vec3 point=hit.getType()==HitResult.Type.MISS?end:hit.getLocation();

        double distance=start.distanceToSqr(point);
        for(Entity e:Minecraft.getInstance().level.getEntities(p,new AABB(start,point).inflate(1))) {
            if(!e.isAlive() || !e.isPickable() || e.isSpectator())continue;
            Vec3 intersection=e.getBoundingBox().clip(start,point).orElse(null);
            if(intersection!=null && start.distanceToSqr(intersection)<distance) { point=intersection; distance=start.distanceToSqr(point); }
        }
        return point;
    }
    public static Object projectilePearlTop(Object object,double range) {
        var p=(Entity)object;var level=Minecraft.getInstance().level;
        Vec3 start=p.getEyePosition(),end=start.add(p.calculateViewVector(p.getXRot(),p.getYRot()).scale(range));
        var hit=level.clipIncludingBorder(new ClipContext(start,end,ClipContext.Block.COLLIDER,ClipContext.Fluid.NONE,p));
        if(hit.getType()!=HitResult.Type.BLOCK || hit.getDirection().getAxis()==net.minecraft.core.Direction.Axis.Y)return null;

        if(((Vec3)projectilePoint(object,range)).distanceToSqr(hit.getLocation())>.0001)return null;
        BlockPos block=hit.getBlockPos();
        double half=p.getBbWidth()*.5+.02;
        java.util.ArrayList<Double> candidates=new java.util.ArrayList<>();
        for(AABB local:level.getBlockState(block).getCollisionShape(level,block).toAabbs()) {
            AABB box=local.move(block);
            Vec3 h=hit.getLocation();
            if(h.x<box.minX-.001 || h.x>box.maxX+.001 || h.z<box.minZ-.001 || h.z>box.maxZ+.001
                || h.y<(box.minY+box.maxY)*.5 || h.y>box.maxY+.001)continue;
            if(box.getXsize()<half*2 || box.getZsize()<half*2)continue;
            for(double fx:new double[]{.5,.2,.8})for(double fz:new double[]{.5,.2,.8}) {
                double x=box.minX+half+(box.getXsize()-half*2)*fx;
                double z=box.minZ+half+(box.getZsize()-half*2)*fz;
                AABB space=new AABB(x-half,box.maxY+.001,z-half,x+half,box.maxY+p.getBbHeight()+.001,z+half);
                if(!level.getWorldBorder().isWithinBounds(space) || !level.noCollision(p,space))continue;
                candidates.add(x);candidates.add(box.maxY);candidates.add(z);
            }
        }
        if(candidates.isEmpty())return null;
        double[] result=new double[candidates.size()];
        for(int i=0;i<result.length;i++)result[i]=candidates.get(i);
        return result;
    }
    public static boolean projectileClear(Object object, Object velocity, double ticks, double gravity, double drag, int mode, double acceleration) {
        var p=(Entity)object; var level=Minecraft.getInstance().level;
        Vec3 motion=(Vec3)velocity;
        double horizontal=Math.hypot(motion.x,motion.z);
        Vec3 pos=mode==5?p.getEyePosition().add(motion.x/horizontal*.3,0,motion.z/horizontal*.3):p.getEyePosition().add(0,-.1,0);
        double[] v={motion.x,motion.y,motion.z};
        for(int tick=0;tick<Math.ceil(ticks);++tick) {
            if(!level.hasChunkAt(BlockPos.containing(pos)) || level.getFluidState(BlockPos.containing(pos)).is(FluidTags.WATER))return false;
            TrajectoryPhysics.before(v,mode,gravity,drag,acceleration,false);
            double fraction=Math.min(1,ticks-tick);
            Vec3 end=pos.add(v[0]*fraction,v[1]*fraction,v[2]*fraction);
            var hit=level.clipIncludingBorder(new ClipContext(pos,end,ClipContext.Block.COLLIDER,ClipContext.Fluid.NONE,p));
            if(hit.getType()!=HitResult.Type.MISS && (tick+fraction<ticks-.001 || hit.getLocation().distanceToSqr(end)>.04))return false;
            pos=end; TrajectoryPhysics.after(v,mode,gravity,drag,false);
        }
        return true;
    }
}
