package dev.onyx.bridge;

import java.util.Arrays;
import java.util.List;
import java.lang.reflect.Method;
import net.minecraft.client.Minecraft;
import net.minecraft.client.Camera;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.component.DataComponents;
import net.minecraft.tags.FluidTags;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.HumanoidArm;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.projectile.*;
import net.minecraft.world.entity.projectile.throwableitemprojectile.ThrownEnderpearl;
import net.minecraft.world.entity.projectile.arrow.*;
import net.minecraft.world.entity.projectile.hurtingprojectile.*;
import net.minecraft.world.entity.projectile.hurtingprojectile.windcharge.*;
import net.minecraft.world.item.*;
import net.minecraft.world.item.component.ChargedProjectiles;
import net.minecraft.world.item.enchantment.EnchantmentHelper;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.phys.*;
import org.joml.Matrix4f;




public final class TrajectoryAccess {
    private TrajectoryAccess() {}
    private static final int HEADER = 20, LIMIT = 32;


    private static final double[] BUFFER = new double[HEADER + LIMIT * (2 + 241 * 3)];
    private static final int SMOOTH_POINTS=97;
    private static final double[][][] HELD_SHAPES=new double[2][LIMIT][SMOOTH_POINTS*3];
    private static final double[] SMOOTH_SCRATCH=new double[SMOOTH_POINTS*3];
    private static final long[][] SHAPE_TIME=new long[2][LIMIT];
    private static final Item[] SHAPE_ITEM=new Item[2];
    private static java.lang.ref.WeakReference<Player> shapePlayer=new java.lang.ref.WeakReference<>(null);
    private static int smoothHeld(Player player, ItemStack stack, int hand, double[] out, int begin, int end) {
        if(shapePlayer.get()!=player) {
            shapePlayer=new java.lang.ref.WeakReference<>(player);
            for(long[] times:SHAPE_TIME)Arrays.fill(times,0);
        }
        if(SHAPE_ITEM[hand]!=stack.getItem()) {
            SHAPE_ITEM[hand]=stack.getItem();Arrays.fill(SHAPE_TIME[hand],0);
        }
        long now=System.nanoTime();
        for(int header=begin,shot=0;header<end && shot<LIMIT;shot++) {
            int oldSize=2+(int)out[header]*3, newSize=2+SMOOTH_POINTS*3;

            int tail=end-header-oldSize;
            if(newSize>oldSize)System.arraycopy(out,header+oldSize,out,header+newSize,tail);
            double seconds=(now-SHAPE_TIME[hand][shot])*1e-9;
            TrajectoryPhysics.smoothPath(out,header,HELD_SHAPES[hand][shot],SMOOTH_SCRATCH,
                seconds,SHAPE_TIME[hand][shot]==0 || seconds>.3);
            if(newSize<oldSize)System.arraycopy(out,header+oldSize,out,header+newSize,tail);
            SHAPE_TIME[hand][shot]=now;
            end+=newSize-oldSize;header+=newSize;
        }
        return end;
    }
    private static final float[] MATRIX = new float[16];
    private static java.lang.ref.WeakReference<Player> motionPlayer=new java.lang.ref.WeakReference<>(null);
    private static int motionTick;
    private static Vec3 previousMotion=Vec3.ZERO, currentMotion=Vec3.ZERO;
    private static Vec3 heldMotion(Player player,float partial) {
        Vec3 motion=(Vec3)AimbotAccess.projectileMotion(player);
        if(motionPlayer.get()!=player || player.tickCount<motionTick || player.tickCount>motionTick+1) {
            motionPlayer=new java.lang.ref.WeakReference<>(player); previousMotion=motion;
        } else if(player.tickCount!=motionTick)previousMotion=currentMotion;
        motionTick=player.tickCount;currentMotion=motion;
        return previousMotion.lerp(currentMotion,Math.max(0,Math.min(1,partial)));
    }
    private static final Method AIR = method(AbstractArrow.class, "getAirDrag");
    private static final Method WATER = method(AbstractArrow.class, "getWaterInertia");
    private static final Method INERTIA = method(AbstractHurtingProjectile.class, "getInertia");
    private static final Method LIQUID = method(AbstractHurtingProjectile.class, "getLiquidInertia");
    private static final Method GROUND = method(AbstractArrow.class, "isInGround");
    private static final Method ATTACHED = method(FireworkRocketEntity.class, "isAttachedToEntity");
    private static Method method(Class<?> type, String name) {
        try { Method m = type.getDeclaredMethod(name); m.setAccessible(true); return m; }
        catch (ReflectiveOperationException e) { throw new ExceptionInInitializerError(e); }
    }
    private static double number(Method m, Object object) throws ReflectiveOperationException {
        return ((Number)m.invoke(object)).doubleValue();
    }


    public static double[] snapshot(boolean held, boolean flying, int ticks, double range) throws ReflectiveOperationException {
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || !mc.isSameThread() || mc.level == null || mc.player == null) return null;
        Camera camera = mc.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        ticks = Math.max(20, Math.min(240, ticks));
        range = Math.max(16, Math.min(256, range));
        double[] out = BUFFER; out[19]=0;
        float partial = camera.getCameraEntityPartialTicks(mc.getDeltaTracker());
        float[] matrix = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(MATRIX);
        for (int i=0;i<16;i++) out[i] = matrix[i];
        Vec3 eye = camera.position();
        out[16]=eye.x; out[17]=eye.y; out[18]=eye.z;
        int at = HEADER;
        if (!mc.player.isSpectator()) {
            for (InteractionHand hand : InteractionHand.values()) {
                if (mc.player.isUsingItem() && mc.player.getUsedItemHand() != hand) continue;
                ItemStack stack=mc.player.getItemInHand(hand);
                float[] silent=AuraBridge.projectileRotation(mc.player,stack,partial);


                if(held || (silent!=null && silent[6]>=0)) {
                    int begin=at;
                    at = held(mc,stack,out,at,ticks,range,partial,silent);
                    if(at>begin) {
                        at=smoothHeld(mc.player,stack,hand.ordinal(),out,begin,at);
                        if(!(stack.getItem() instanceof FireworkRocketItem)) {
                            Vec3 anchor=handAnchor(mc,camera,hand,partial);
                            for(int header=begin;header<at;header+=2+(int)out[header]*3)
                                TrajectoryPhysics.handOrigin(out,header,anchor.x,anchor.y,anchor.z);
                        }
                        if(stack.getItem() instanceof EnderpearlItem)TrajectoryPhysics.neutralImpact(out,begin,at);
                        for(int header=begin;header<at;header+=2+(int)out[header]*3)
                            out[header+1]=(int)out[header+1] | 4;

                    }
                }
            }
        }
        if (flying) {
            for (Entity entity : mc.level.entitiesForRendering()) {
                if (out[19] >= LIMIT) break;
                if (!(entity instanceof Projectile p) || !p.isAlive() || p.distanceToSqr(eye) > range*range
                    || p.getDeltaMovement().lengthSqr() < 1e-8) continue;
                if (p instanceof AbstractArrow && (Boolean)GROUND.invoke(p)) continue;
                if (p instanceof FireworkRocketEntity && (Boolean)ATTACHED.invoke(p)) continue;

                if (p.noPhysics) continue;
                int mode = 0;
                double air = 0.99F, water = 0.8F, acceleration = 0, gravity = p.getGravity();
                if (p instanceof AbstractArrow) { air=number(AIR,p); water=number(WATER,p); }
                else if (p instanceof ThrowableProjectile) mode=1;
                else if (p instanceof AbstractHurtingProjectile h) {
                    mode=2; air=number(INERTIA,p); water=number(LIQUID,p); acceleration=h.accelerationPower;
                } else if (p instanceof FireworkRocketEntity rocket) { mode=rocket.isShotAtAngle()?3:4; air=water=1; }
                else if (p instanceof FishingHook) { mode=5; gravity=0.03; air=water=0.92; }


                int begin=at;
                at = trace(mc.level,p,p.getOwner(),p.getPosition(partial),p.getDeltaMovement(),mode,gravity,air,water,
                    acceleration,out,at,ticks,range);
                if(p instanceof ThrownEnderpearl)TrajectoryPhysics.neutralImpact(out,begin,at);
            }
        }
        return Arrays.copyOf(out,at);
    }
    private static Vec3 handAnchor(Minecraft mc,Camera camera,InteractionHand hand,float partial) {
        boolean right=(mc.player.getMainArm()==HumanoidArm.RIGHT)==(hand==InteractionHand.MAIN_HAND);
        double side=right?1:-1;
        if(mc.options.getCameraType().isFirstPerson() && camera.entity()==mc.player) {
            var forward=camera.forwardVector();var left=camera.leftVector();var up=camera.upVector();
            float[] item=HandAccess.trajectoryAnchor(hand.ordinal());
            if(item!=null) {
                var inverse=camera.getViewRotationProjectionMatrix(new Matrix4f()).invert();
                var point=new org.joml.Vector4f(item[0],item[1],0,1).mul(inverse);
                if(Math.abs(point.w)>1e-6f) {
                    Vec3 offset=new Vec3(point.x/point.w,point.y/point.w,point.z/point.w);
                    double depth=offset.x*forward.x()+offset.y*forward.y()+offset.z*forward.z();
                    if(depth>1e-6 && Double.isFinite(depth))return camera.position().add(offset.scale(.55/depth));
                }
            }
            return camera.position().add(forward.x()*.55-left.x()*side*.28-up.x()*.22,
                forward.y()*.55-left.y()*side*.28-up.y()*.22,
                forward.z()*.55-left.z()*side*.28-up.z()*.22);
        }
        double yaw=Math.toRadians(mc.player.getViewYRot(partial));
        return mc.player.getEyePosition(partial).add(Math.cos(yaw)*side*.32-Math.sin(yaw)*.25,
            -.5,Math.sin(yaw)*side*.32+Math.cos(yaw)*.25);
    }
    private static int held(Minecraft mc, ItemStack stack, double[] out, int at, int ticks, double range, float partial, float[] silent) {
        if (stack.isEmpty() || out[19] >= LIMIT) return at;
        Player player=mc.player;
        Item item=stack.getItem();
        double speed=1.5, gravity=0.03, air=0.99F, water=0.8F, acceleration=0;
        int mode=1, count=1;
        float pitchOffset=0;
        boolean inherit=true;
        List<ItemStack> charged = List.of();
        if (item instanceof BowItem) {
            boolean charging=player.isUsingItem() && player.getUseItem()==stack;
            speed=silent!=null?silent[5]:TrajectoryPhysics.bowPreviewSpeed(player.getTicksUsingItem(),charging,partial);
            if (!(speed>0)) return at;
            gravity=0.05; mode=0; water=0.6F;
        } else if (item instanceof CrossbowItem) {
            ChargedProjectiles component=stack.get(DataComponents.CHARGED_PROJECTILES);
            if (component==null || component.isEmpty()) return at;
            charged=component.itemCopies(); count=charged.size();
            mode=0; speed=component.contains(Items.FIREWORK_ROCKET)?1.6F:3.15F; gravity=0.05; water=0.6F; inherit=false;
        } else if (item instanceof TridentItem) {
            if (EnchantmentHelper.getTridentSpinAttackStrength(stack,player)>0) return at;
            speed=2.5; gravity=0.05; mode=0; water=0.99F;
        } else if (item instanceof SnowballItem || item instanceof EggItem || item instanceof EnderpearlItem) {

        } else if (item instanceof SplashPotionItem || item instanceof LingeringPotionItem) {
            speed=0.5; gravity=0.05; pitchOffset=-20;
        } else if (item instanceof ExperienceBottleItem) {
            speed=0.7; gravity=0.07; pitchOffset=-20;
        } else if (item instanceof WindChargeItem) {
            mode=2; speed=1.5; gravity=0; air=water=1; inherit=false;
        } else if (item instanceof FireChargeItem) {


            mode=2; speed=TrajectoryPhysics.FIREBALL_SPEED; gravity=0; air=TrajectoryPhysics.FIREBALL_DRAG;
            acceleration=TrajectoryPhysics.FIREBALL_ACCELERATION; inherit=false;
        } else if (item instanceof FishingRodItem) {
            if (player.fishing!=null) return at;
            mode=5; speed=1.1; gravity=0.03; air=water=0.92; inherit=false;
        } else if (item instanceof FireworkRocketItem) {

            if (!(mc.hitResult instanceof BlockHitResult hit) || hit.getType()!=HitResult.Type.BLOCK) return at;
            return trace(mc.level,player,player,hit.getLocation().add(0,0.01,0),new Vec3(0,0.05,0),4,0,1,1,0,out,at,ticks,range);
        } else return at;
        if(silent!=null)speed=silent[5];
        int targetId=silent!=null?(int)silent[6]:-1;
        double targetTicks=targetId>=0?silent[7]:0;
        if(targetTicks>0) {
            ticks=Math.max(ticks,(int)Math.ceil(targetTicks));

            range=Math.max(range,(speed+Math.sqrt(silent[2]*silent[2]+silent[3]*silent[3]+silent[4]*silent[4]))*targetTicks+1);
        }
        double launchYaw=silent!=null?silent[0]:player.getViewYRot(partial);
        double launchPitch=silent!=null?silent[1]:player.getViewXRot(partial);
        Vec3 eyes=player.getEyePosition(partial);
        Vec3 start = eyes.add(0,-0.1,0);
        if (mode==5) {
            double yaw=Math.toRadians(launchYaw);
            double tangent=Math.max(-5,Math.min(5,-Math.tan(Math.toRadians(launchPitch))));
            Vec3 cast=new Vec3(-Math.sin(yaw),tangent,Math.cos(yaw));
            start=eyes.add(-Math.sin(yaw)*0.3,0,Math.cos(yaw)*0.3);
            return trace(mc.level,player,player,start,cast.scale(0.6/cast.length()+0.5),
                mode,gravity,air,water,0,out,at,ticks,range,targetTicks,targetId);
        }
        for (int i=0; i<count && out[19]<LIMIT; i++) {
            double shotSpeed=speed, shotGravity=gravity;
            int shotMode=mode;
            if (!charged.isEmpty() && charged.get(i).is(Items.FIREWORK_ROCKET)) { shotMode=3; shotGravity=0; shotSpeed=1.6F; }


            double yaw=Math.toRadians(launchYaw), pitch=Math.toRadians(launchPitch);
            Vec3 direction=new Vec3(-Math.sin(yaw)*Math.cos(pitch),-Math.sin(pitch+Math.toRadians(pitchOffset)),Math.cos(yaw)*Math.cos(pitch)).normalize();
            if (count>1) {
                double angle=Math.toRadians(i==0 ? 0 : ((i+1)/2)*10*(i%2==1 ? -1 : 1));
                Vec3 up=new Vec3(Math.sin(yaw)*Math.sin(pitch),Math.cos(pitch),-Math.cos(yaw)*Math.sin(pitch));
                direction=direction.scale(Math.cos(angle)).add(up.cross(direction).scale(Math.sin(angle)));
            }
            Vec3 velocity=direction.scale(shotSpeed);
            if (inherit) {
                Vec3 movement=silent!=null?new Vec3(silent[2],silent[3],silent[4]):heldMotion(player,partial);
                velocity=velocity.add(movement);
            }
            at=trace(mc.level,player,player,start,velocity,shotMode,shotGravity,air,water,acceleration,out,at,ticks,range,i==0?targetTicks:0,i==0?targetId:-1);
        }
        return at;
    }
    private static int trace(ClientLevel level, Entity source, Entity owner, Vec3 pos, Vec3 velocity,
        int mode, double gravity, double air, double liquid, double acceleration,
        double[] out, int at, int ticks, double range) {
        return trace(level,source,owner,pos,velocity,mode,gravity,air,liquid,acceleration,out,at,ticks,range,0,-1);
    }
    private static int trace(ClientLevel level, Entity source, Entity owner, Vec3 pos, Vec3 velocity,
        int mode, double gravity, double air, double liquid, double acceleration,
        double[] out, int at, int ticks, double range, double targetTicks, int targetId) {
        if(targetTicks>0)ticks=Math.min(ticks,(int)Math.ceil(targetTicks));
        int header=at; at+=2;
        out[19]++;
        double[] v={velocity.x,velocity.y,velocity.z};
        Vec3 origin=pos;
        AABB extent=new AABB(pos,pos);
        out[at++]=pos.x; out[at++]=pos.y; out[at++]=pos.z;
        out[header]=1; out[header+1]=0;
        for (int tick=0;tick<ticks;tick++) {
            BlockPos cell=BlockPos.containing(pos);
            if (!level.hasChunkAt(cell) || pos.y < level.getMinY()-16) break;
            boolean water=level.getFluidState(cell).is(FluidTags.WATER);
            double drag=water?liquid:air;
            TrajectoryPhysics.before(v,mode,gravity,drag,acceleration,water);
            double fraction=targetTicks>0?Math.min(1,targetTicks-tick):1;
            Vec3 next=pos.add(v[0]*fraction,v[1]*fraction,v[2]*fraction);
            if (!Double.isFinite(next.x) || !Double.isFinite(next.y) || !Double.isFinite(next.z)) break;
            if (next.distanceToSqr(origin)>range*range) break;
            BlockHitResult block=level.clipIncludingBorder(new ClipContext(pos,next,ClipContext.Block.COLLIDER,ClipContext.Fluid.NONE,source));
            Vec3 end=block.getType()==HitResult.Type.MISS?next:block.getLocation();
            int hit=block.getType()==HitResult.Type.MISS?(targetTicks>0 && tick+fraction>=targetTicks-1e-6?2:0):1;
            out[at++]=end.x; out[at++]=end.y; out[at++]=end.z;
            out[header]++;
            extent=extent.minmax(new AABB(end,end));
            if (hit!=0) { out[header+1]=hit; break; }
            pos=next;
            if (mode==5 && water) break;
            TrajectoryPhysics.after(v,mode,gravity,drag,water);
        }


        List<Entity> candidates=level.getEntities(source,extent.inflate(.3));
        AABB ownerBounds=owner==null?null:owner.getBoundingBox().inflate(.3);
        AABB[] bounds=new AABB[candidates.size()];
        boolean[] sharesOwner=new boolean[candidates.size()];
        for(int i=0;i<candidates.size();i++) {
            Entity target=candidates.get(i);
            if(target.getId()!=targetId && target.isAlive() && !target.isSpectator() && target.canBeHitByProjectile())bounds[i]=target.getBoundingBox().inflate(.3);
            sharesOwner[i]=owner!=null && target.isPassengerOfSameVehicle(owner);
        }
        boolean leftOwner=ownerBounds==null || !ownerBounds.contains(origin);
        int points=(int)out[header];
        for(int segment=1;segment<points;segment++) {
            int from=header+2+(segment-1)*3, to=from+3;
            Vec3 a=new Vec3(out[from],out[from+1],out[from+2]);
            Vec3 b=new Vec3(out[to],out[to+1],out[to+2]);
            double nearest=a.distanceToSqr(b);Vec3 impact=null;
            for(int i=0;i<bounds.length;i++) {
                AABB box=bounds[i];
                if(box==null || (!leftOwner && sharesOwner[i]))continue;
                Vec3 point=box.contains(a)?a:box.clip(a,b).orElse(null);
                if(point!=null && a.distanceToSqr(point)<nearest) {nearest=a.distanceToSqr(point);impact=point;}
            }
            if(impact!=null) {
                out[to]=impact.x;out[to+1]=impact.y;out[to+2]=impact.z;
                out[header]=segment+1;out[header+1]=2;
                return to+3;
            }
            if(!leftOwner && !ownerBounds.contains(b))leftOwner=true;
        }
        return at;
    }
}
