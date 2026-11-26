package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.MultiPlayerGameMode;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.core.component.DataComponents;
import net.minecraft.tags.ItemTags;
import net.minecraft.world.*;
import net.minecraft.world.entity.*;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.player.Input;
import net.minecraft.world.phys.*;
import net.minecraft.world.level.ClipContext;
import java.lang.reflect.*;
import java.nio.file.*;
import java.util.*;
import com.google.gson.*;





public final class GameAccess extends MovementAccess {
    private GameAccess() {}
    public static Object client() { return Minecraft.getInstance(); }
    public static boolean enabled() { return NativeBridge.enabled; }
    public static boolean sameThread() { return Minecraft.getInstance().isSameThread(); }
    public static void enqueueCleanup() { Minecraft.getInstance().execute(AuraBridge::cleanupPending); }
    public static Object player() { return Minecraft.getInstance().player; }
    public static Object world() { return Minecraft.getInstance().level; }
    public static Object mode() { return Minecraft.getInstance().gameMode; }
    public static Object camera() { return Minecraft.getInstance().getCameraEntity(); }
    public static Object connection() { return Minecraft.getInstance().getConnection(); }
    public static boolean screenOpen() { return Minecraft.getInstance().gui.screen() != null; }
    public static int tickCount(Object e) { return ((Entity)e).tickCount; }
    public static void setMotion(Object e, Object v) { ((Entity)e).setDeltaMovement((Vec3)v); }
    public static boolean attackPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundAttackPacket; }
    public static boolean actionPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundPlayerActionPacket; }
    public static boolean interactPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundInteractPacket; }
    public static boolean tickEndPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundClientTickEndPacket; }
    public static boolean carriedPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundSetCarriedItemPacket; }
    public static boolean gameListener(Object listener) { return listener instanceof net.minecraft.client.multiplayer.ClientPacketListener; }
    public static boolean useDown() { return Minecraft.getInstance().options.keyUse.isDown(); }
    public static boolean attackDown() { return Minecraft.getInstance().options.keyAttack.isDown(); }
    public static boolean jumpDown() { return Minecraft.getInstance().options.keyJump.isDown(); }
    public static boolean dropDown() { return Minecraft.getInstance().options.keyDrop.isDown(); }
    public static double sensitivity() { return Minecraft.getInstance().options.sensitivity().get(); }
    public static boolean firstPerson() { return Minecraft.getInstance().options.getCameraType().isFirstPerson(); }
    public static boolean scoping(Object p) { return ((LocalPlayer)p).isScoping(); }
    public static long nanoTime() { return System.nanoTime(); }
    public static float sin(float v) { return net.minecraft.util.Mth.sin(v); }
    public static float cos(float v) { return net.minecraft.util.Mth.cos(v); }
    public static double atan2(double y, double x) { return net.minecraft.util.Mth.atan2(y, x); }
    public static Object iterator(Object iterable) { return ((Iterable<?>)iterable).iterator(); }
    public static boolean hasNext(Object iterator) { return ((Iterator<?>)iterator).hasNext(); }
    public static Object next(Object iterator) { return ((Iterator<?>)iterator).next(); }
    public static Object entities() { return Minecraft.getInstance().level.entitiesForRendering(); }
    public static Object entityById(int id) {
        var level = Minecraft.getInstance().level;
        return level == null ? null : level.getEntity(id);
    }
    public static boolean living(Object e) { return e instanceof LivingEntity; }


    public static boolean playerBody(Object e) { return e instanceof Player; }
    public static boolean isPlayer(Object e) { return e instanceof Player && !npc(e); }







    public static boolean npc(Object e) {
        if (!(e instanceof Player player)) return false;
        Minecraft client = Minecraft.getInstance();
        if (player == client.player || player.getUUID().version() != 2) return false;
        var connection = client.getConnection();
        return connection == null || connection.getPlayerInfo(player.getUUID()) == null;
    }
    public static boolean armorStand(Object e) { return e instanceof net.minecraft.world.entity.decoration.ArmorStand; }
    public static boolean animal(Object e) { return e instanceof net.minecraft.world.entity.animal.Animal; }
    public static boolean mob(Object e) { return e instanceof Mob; }
    public static int id(Object e) { return ((Entity)e).getId(); }
    public static boolean alive(Object e) { return ((Entity)e).isAlive(); }
    public static boolean spectator(Object e) { return ((Entity)e).isSpectator(); }
    public static boolean attackable(Object e) { return ((Entity)e).isAttackable(); }
    public static boolean invisible(Object e) { return ((Entity)e).isInvisible(); }
    public static boolean sight(Object p, Object e) { return ((LivingEntity)p).hasLineOfSight((Entity)e); }
    public static boolean passenger(Object e) { return ((Entity)e).isPassenger(); }
    public static int armor(Object e) { return ((LivingEntity)e).getArmorValue(); }
    public static boolean allied(Object p, Object e) { return ((Player)p).isAlliedTo((Entity)e); }
    public static Object name(Object e) { return ((Player)e).getScoreboardName(); }
    public static Object color(Object e) { return ((Player)e).getDisplayName().getStyle().getColor(); }
    public static Object slots() { return EquipmentSlot.values(); }
    public static Object feet() { return EquipmentSlot.FEET; }
    public static Object legs() { return EquipmentSlot.LEGS; }
    public static Object chest() { return EquipmentSlot.CHEST; }
    public static Object head() { return EquipmentSlot.HEAD; }
    public static Object dye(Object e, Object slot) { return ((LivingEntity)e).getItemBySlot((EquipmentSlot)slot).get(DataComponents.DYED_COLOR); }
    public static boolean equal(Object a, Object b) { return a.equals(b); }
    public static boolean isSame(Object a, Object b) { return a == b; }
    public static Object classOf(Object o) { return o.getClass(); }
    public static Object entityTypeName(Object e) { return ((Entity)e).getType().toString(); }
    public static float yaw(Object e) { return ((Entity)e).getYRot(); }
    public static float pitch(Object e) { return ((Entity)e).getXRot(); }
    public static void yaw(Object e, float v) { ((Entity)e).setYRot(v); }
    public static void pitch(Object e, float v) { ((Entity)e).setXRot(v); }
    public static double x(Object e) { return ((Entity)e).getX(); }
    public static double y(Object e) { return ((Entity)e).getY(); }
    public static double z(Object e) { return ((Entity)e).getZ(); }
    public static double oldX(Object e) { return ((Entity)e).xo; }
    public static double oldY(Object e) { return ((Entity)e).yo; }
    public static double oldZ(Object e) { return ((Entity)e).zo; }
    public static float attackAnim(Object e) { return ((LivingEntity)e).attackAnim; }
    public static Object eyes(Object e) { return ((Entity)e).getEyePosition(); }
    public static Object position(Object e) { return ((Entity)e).position(); }
    public static Object motion(Object e) { return ((LivingEntity)e).getDeltaMovement(); }
    public static Object view(Object e, float pitch, float yaw) { return ((Entity)e).calculateViewVector(pitch, yaw); }
    public static Object box(Object e) { return ((Entity)e).getBoundingBox(); }
    public static float pickRadius(Object e) { return ((Entity)e).getPickRadius(); }
    public static double interactionRange(Object e) { return ((LivingEntity)e).getAttributeValue(net.minecraft.world.entity.ai.attributes.Attributes.ENTITY_INTERACTION_RANGE); }
    public static double vx(Object v) { return ((Vec3)v).x; }
    public static double vy(Object v) { return ((Vec3)v).y; }
    public static double vz(Object v) { return ((Vec3)v).z; }
    public static Object vec(double x, double y, double z) { return new Vec3(x,y,z); }
    public static Object add(Object v, Object w) { return ((Vec3)v).add((Vec3)w); }
    public static Object subtract(Object v, Object w) { return ((Vec3)v).subtract((Vec3)w); }
    public static Object scale(Object v, double s) { return ((Vec3)v).scale(s); }
    public static double lengthSquared(Object v) { return ((Vec3)v).lengthSqr(); }
    public static double distanceSquared(Object v, Object w) { return ((Vec3)v).distanceToSqr((Vec3)w); }
    public static double boxDistance(Object b, Object v) { return ((AABB)b).distanceToSqr((Vec3)v); }
    public static double minX(Object b) { return ((AABB)b).minX; }
    public static double minY(Object b) { return ((AABB)b).minY; }
    public static double minZ(Object b) { return ((AABB)b).minZ; }
    public static double maxX(Object b) { return ((AABB)b).maxX; }
    public static double maxY(Object b) { return ((AABB)b).maxY; }
    public static double maxZ(Object b) { return ((AABB)b).maxZ; }
    public static double sizeX(Object b) { return ((AABB)b).getXsize(); }
    public static double sizeY(Object b) { return ((AABB)b).getYsize(); }
    public static double sizeZ(Object b) { return ((AABB)b).getZsize(); }
    public static Object deflate(Object b, double v) { return ((AABB)b).deflate(v); }
    public static Object inflate(Object b, double v) { return ((AABB)b).inflate(v); }
    public static Object moveBox(Object b, double x, double y, double z) { return ((AABB)b).move(x,y,z); }
    public static boolean contains(Object b, Object v) { return ((AABB)b).contains((Vec3)v); }
    public static Object center(Object b) { return ((AABB)b).getCenter(); }
    public static Object lerp(Object a, Object b, double f) { return ((Vec3)a).lerp((Vec3)b, f); }
    public static boolean clipBox(Object b, Object a, Object end) { return ((AABB)b).clip((Vec3)a, (Vec3)end).isPresent(); }
    public static Object expand(Object b, Object motion) { return ((AABB)b).expandTowards((Vec3)motion); }
    public static Object standingBox(Object e, Object position) { return ((Entity)e).getDimensions(Pose.STANDING).makeBoundingBox((Vec3)position); }
    public static boolean supported(Object e, Object box) { return Minecraft.getInstance().level.findSupportingBlock((Entity)e, (AABB)box).isPresent(); }
    public static Object blockPositions(Object box) { return BlockPos.betweenClosed((AABB)box); }
    public static Object block(Object pos) { return Minecraft.getInstance().level.getBlockState((BlockPos)pos).getBlock(); }
    public static Object web() { return net.minecraft.world.level.block.Blocks.COBWEB; }
    public static int hurtTime(Object p) { return ((LivingEntity)p).hurtTime; }
    public static boolean ground(Object p) { return ((LivingEntity)p).onGround(); }
    public static boolean climb(Object p) { return ((LivingEntity)p).onClimbable(); }
    public static boolean water(Object p) { return ((LivingEntity)p).isInWater(); }
    public static boolean lava(Object p) { return ((LivingEntity)p).isInLava(); }
    public static boolean noGravity(Object p) { return ((LivingEntity)p).isNoGravity(); }
    public static boolean flying(Object p) { return ((Player)p).getAbilities().flying; }
    public static boolean fallFlying(Object p) { return ((LivingEntity)p).isFallFlying(); }
    public static boolean sprinting(Object p) { return ((LivingEntity)p).isSprinting(); }
    public static void sprinting(Object p, boolean value) { ((LivingEntity)p).setSprinting(value); }
    public static void sprintKey(boolean down) { Minecraft.getInstance().options.keySprint.setDown(down); }
    public static double fallDistance(Object p) { return ((LivingEntity)p).fallDistance; }
    public static Object levitation() { return net.minecraft.world.effect.MobEffects.LEVITATION; }
    public static Object blindness() { return net.minecraft.world.effect.MobEffects.BLINDNESS; }
    public static Object slowFalling() { return net.minecraft.world.effect.MobEffects.SLOW_FALLING; }
    @SuppressWarnings("unchecked")
    public static boolean effect(Object p, Object effect) { return ((LivingEntity)p).hasEffect((net.minecraft.core.Holder<net.minecraft.world.effect.MobEffect>)effect); }
    public static float cooldown(Object p, float partial) { return ((Player)p).getAttackStrengthScale(partial); }
    public static float attackDelay(Object p) { return ((Player)p).getCurrentItemAttackStrengthDelay(); }
    public static boolean using(Object p) { return ((Player)p).isUsingItem(); }
    public static Object useItem(Object p) { return ((Player)p).getUseItem(); }
    public static Object usedHand(Object p) { return ((Player)p).getUsedItemHand(); }
    public static Object mainHand() { return InteractionHand.MAIN_HAND; }
    public static Object offHand() { return InteractionHand.OFF_HAND; }
    public static boolean rightArm(Object p) { return ((Player)p).getMainArm() == HumanoidArm.RIGHT; }
    public static Object itemInHand(Object p, Object h) { return ((Player)p).getItemInHand((InteractionHand)h); }
    public static boolean sword(Object s) { return ((net.minecraft.world.item.ItemStack)s).is(ItemTags.SWORDS); }
    public static boolean blockAnimation(Object s) { return ((net.minecraft.world.item.ItemStack)s).getUseAnimation() == net.minecraft.world.item.ItemUseAnimation.BLOCK; }
    public static boolean itemEnabled(Object s) { return ((net.minecraft.world.item.ItemStack)s).isItemEnabled(Minecraft.getInstance().level.enabledFeatures()); }
    public static boolean itemCooldown(Object p, Object s) { return ((Player)p).getCooldowns().isOnCooldown((net.minecraft.world.item.ItemStack)s); }
    public static void attack(Object p, Object target) { Minecraft.getInstance().gameMode.attack((Player)p, (Entity)target); }
    public static void swing(Object p, Object hand) { ((Player)p).swing((InteractionHand)hand); }


    public static long alContext() { return org.lwjgl.openal.ALC10.alcGetCurrentContext(); }
    public static int alBuffer(Object pcm, int rate) {
        org.lwjgl.openal.AL10.alGetError();
        int id = org.lwjgl.openal.AL10.alGenBuffers();
        if (org.lwjgl.openal.AL10.alGetError() != 0) return 0;
        org.lwjgl.openal.AL10.alBufferData(id, org.lwjgl.openal.AL10.AL_FORMAT_MONO16, (short[])pcm, rate);
        if (org.lwjgl.openal.AL10.alGetError() == 0) return id;
        org.lwjgl.openal.AL10.alDeleteBuffers(id);
        return 0;
    }
    public static int alSource() {
        org.lwjgl.openal.AL10.alGetError();
        int id = org.lwjgl.openal.AL10.alGenSources();
        if (org.lwjgl.openal.AL10.alGetError() != 0) return 0;
        org.lwjgl.openal.AL10.alSourcei(id, org.lwjgl.openal.AL10.AL_SOURCE_RELATIVE, org.lwjgl.openal.AL10.AL_TRUE);
        org.lwjgl.openal.AL10.alSource3f(id, org.lwjgl.openal.AL10.AL_POSITION, 0, 0, 0);
        org.lwjgl.openal.AL10.alSourcef(id, org.lwjgl.openal.AL10.AL_ROLLOFF_FACTOR, 0);

        org.lwjgl.openal.AL10.alSourcef(id, org.lwjgl.openal.AL10.AL_MAX_GAIN, 1.5f);
        return id;
    }
    public static void alPlay(int source, int buffer, float gain, float pitch) {
        org.lwjgl.openal.AL10.alSourceStop(source);
        org.lwjgl.openal.AL10.alSourcei(source, org.lwjgl.openal.AL10.AL_BUFFER, buffer);
        org.lwjgl.openal.AL10.alSourcef(source, org.lwjgl.openal.AL10.AL_GAIN, gain);
        org.lwjgl.openal.AL10.alSourcef(source, org.lwjgl.openal.AL10.AL_PITCH, pitch);
        org.lwjgl.openal.AL10.alSourcePlay(source);
    }







    public static boolean alOwned(int source) {
        if (source == 0 || !org.lwjgl.openal.AL10.alIsSource(source)) return false;
        return org.lwjgl.openal.AL10.alGetSourcef(source, org.lwjgl.openal.AL10.AL_MAX_GAIN) == 1.5f;
    }
    public static void alDeleteSource(int id) { org.lwjgl.openal.AL10.alSourceStop(id); org.lwjgl.openal.AL10.alDeleteSources(id); }
    public static void alDeleteBuffer(int id) { org.lwjgl.openal.AL10.alDeleteBuffers(id); }

    public static float uiVolume() { return Minecraft.getInstance().options.getFinalSoundSourceVolume(net.minecraft.sounds.SoundSource.UI); }

    public static int damagedEntity(Object p) {
        return p instanceof net.minecraft.network.protocol.game.ClientboundDamageEventPacket d ? d.entityId() : -1;
    }



    public static int swingEntity(Object p) {
        if (!(p instanceof net.minecraft.network.protocol.game.ClientboundAnimatePacket a)) return -1;
        int action=a.getAction();
        return action == net.minecraft.network.protocol.game.ClientboundAnimatePacket.SWING_MAIN_HAND
            || action == net.minecraft.network.protocol.game.ClientboundAnimatePacket.SWING_OFF_HAND ? a.getId() : -1;
    }

    public static int damageCause(Object p) { return ((net.minecraft.network.protocol.game.ClientboundDamageEventPacket)p).sourceCauseId(); }

    public static int damageKind(Object p) {
        var type = ((net.minecraft.network.protocol.game.ClientboundDamageEventPacket)p).sourceType();
        return type.is(net.minecraft.world.damagesource.DamageTypes.PLAYER_ATTACK) ? 1
            : type.is(net.minecraft.world.damagesource.DamageTypes.GENERIC) ? 2 : 0;
    }



    public static int soundKind(Object p) {
        net.minecraft.core.Holder<net.minecraft.sounds.SoundEvent> sound;
        if (p instanceof net.minecraft.network.protocol.game.ClientboundSoundPacket s) sound = s.getSound();
        else if (p instanceof net.minecraft.network.protocol.game.ClientboundSoundEntityPacket s) sound = s.getSound();
        else return 0;
        var event = sound.value();
        if (event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_NODAMAGE) return 1;
        if (event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_STRONG || event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_WEAK
                || event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_CRIT || event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_KNOCKBACK
                || event == net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_SWEEP) return 2;
        String path = event.location().getPath();
        return path.endsWith(".hurt") || path.contains(".hurt_") || path.equals("entity.arrow.hit_player") ? 3 : 4;
    }


    public static double soundDistance(Object p, int entity) {
        if (p instanceof net.minecraft.network.protocol.game.ClientboundSoundEntityPacket s) return s.getId() == entity ? 0 : -1;
        var target = Minecraft.getInstance().level.getEntity(entity);
        if (target == null) return -1;
        var s = (net.minecraft.network.protocol.game.ClientboundSoundPacket)p;
        return target.distanceToSqr(s.getX(), s.getY(), s.getZ());
    }



    public static boolean replaySilenced(Object p, Object listener, int entity) {
        var target = Minecraft.getInstance().level.getEntity(entity);
        if (target == null) return false;
        boolean silent = target.isSilent();
        target.setSilent(true);
        try { replayPacket(p, listener); }
        finally { target.setSilent(silent); }
        return true;
    }

    public static int attackTarget(Object p) {
        return p instanceof net.minecraft.network.protocol.game.ServerboundAttackPacket a ? a.entityId() : -1;
    }




    public static void critBurst(int entity, float amount, float spread) {
        var level = Minecraft.getInstance().level;
        var target = level == null ? null : level.getEntity(entity);
        if (target == null) return;
        var random = level.getRandom();
        float scaled = 16 * amount;
        int tries = (int)scaled + (random.nextFloat() < scaled - (int)scaled ? 1 : 0);
        boolean previousOwn=NoRenderAccess.ownParticles.get();
        NoRenderAccess.ownParticles.set(true);
        try {
        for (int i = 0; i < tries; ++i) {
            double x = random.nextFloat() * 2 - 1, y = random.nextFloat() * 2 - 1, z = random.nextFloat() * 2 - 1;
            if (x * x + y * y + z * z > 1) continue;
            x *= spread; y *= spread; z *= spread;
            level.addParticle(net.minecraft.core.particles.ParticleTypes.CRIT,
                target.getX(x / 4), target.getY(.5 + y / 4), target.getZ(z / 4), x, y + .2, z);
        }
        } finally {NoRenderAccess.ownParticles.set(previousOwn);}

    }

    public static int critAnimation(Object p) {
        return p instanceof net.minecraft.network.protocol.game.ClientboundAnimatePacket a
            && a.getAction() == net.minecraft.network.protocol.game.ClientboundAnimatePacket.CRITICAL_HIT ? a.getId() : -1;
    }

    public static void hitSound(int sound, float pitch, float volume) {
        net.minecraft.sounds.SoundEvent event = switch (sound) {
            case 1 -> net.minecraft.sounds.SoundEvents.BUBBLE_COLUMN_BUBBLE_POP;
            case 2 -> net.minecraft.sounds.SoundEvents.UI_BUTTON_CLICK.value();
            case 3 -> net.minecraft.sounds.SoundEvents.NOTE_BLOCK_HAT.value();
            default -> net.minecraft.sounds.SoundEvents.ITEM_PICKUP;
        };
        Minecraft.getInstance().getSoundManager().play(net.minecraft.client.resources.sounds.SimpleSoundInstance.forUI(event, pitch, volume));
    }
    public static void release(Object mode, Object p) { ((MultiPlayerGameMode)mode).releaseUsingItem((Player)p); }
    private static java.lang.reflect.Field clickCount;






    private static void press(net.minecraft.client.KeyMapping key) throws Exception {
        if (clickCount == null) {
            var f = net.minecraft.client.KeyMapping.class.getDeclaredField("clickCount");
            f.setAccessible(true);
            clickCount = f;
        }
        clickCount.setInt(key, clickCount.getInt(key) + 1);
    }

    public static void nodelayUse() throws Exception { press(Minecraft.getInstance().options.keyUse); }






    public static boolean nodelayBlocks(Object p) {
        var player = (LivingEntity)p;
        if (player.isUsingItem()) return true;
        var stack = player.getMainHandItem();
        return stack.is(ItemTags.SWORDS) || stack.getUseAnimation() == net.minecraft.world.item.ItemUseAnimation.BLOCK
            || stack.getUseDuration(player) > 0;
    }
    private static java.lang.reflect.Field noJumpDelay;
    private static java.lang.reflect.Field jumpDelayField() throws Exception {
        if (noJumpDelay == null) {
            var f = net.minecraft.world.entity.LivingEntity.class.getDeclaredField("noJumpDelay");
            f.setAccessible(true);
            noJumpDelay = f;
        }
        return noJumpDelay;
    }

    public static void jumpResetDelay(Object p, int cap) throws Exception {
        var field = jumpDelayField();
        int current = field.getInt(p);
        int next = Math.min(current, Math.max(1, Math.min(9, cap)));
        if (next != current) field.setInt(p, next);
    }

    public static void nodelayJump(Object p) throws Exception {
        jumpDelayField().setInt(p, 0);
    }

    public static void nodelayDrop(Object p) throws Exception { press(Minecraft.getInstance().options.keyDrop); }
    public static Object use(Object p, Object hand) { return Minecraft.getInstance().gameMode.useItem((Player)p, (InteractionHand)hand); }
    public static void itemUsed(Object hand) { Minecraft.getInstance().gameRenderer.itemInHandRenderer.itemUsed((InteractionHand)hand); }
    public static boolean success(Object result) { return result instanceof InteractionResult.Success; }
    public static boolean fail(Object result) { return result instanceof InteractionResult.Fail; }
    public static boolean clientSwing(Object success) { return ((InteractionResult.Success)success).swingSource() == InteractionResult.SwingSource.CLIENT; }
    public static Object useOn(Object p, Object hit, Object hand) { return Minecraft.getInstance().gameMode.useItemOn((LocalPlayer)p, (InteractionHand)hand, (BlockHitResult)hit); }
    public static Object blockHit(Object eyes, Object end, Object block, Object fluid, Object camera) {
        return Minecraft.getInstance().level.clip(new ClipContext((Vec3)eyes, (Vec3)end, (ClipContext.Block)block, (ClipContext.Fluid)fluid, (Entity)camera));
    }
    public static Object outline() { return ClipContext.Block.OUTLINE; }
    public static Object noFluid() { return ClipContext.Fluid.NONE; }
    public static boolean isBlockHit(Object hit) { return ((HitResult)hit).getType() == HitResult.Type.BLOCK; }
    public static Object field(Object type, Object name) throws Exception { var f = ((Class<?>)type).getDeclaredField((String)name); f.setAccessible(true); return f; }
    public static void setFloat(Object field, Object instance, float value) throws Exception { ((Field)field).setFloat(instance, value); }
    public static Object localPlayerClass() { return LocalPlayer.class; }
    public static Object entityClass() { return Entity.class; }
    public static Object declaredMethod(Object type, Object name) throws Exception { var m = ((Class<?>)type).getDeclaredMethod((String)name); m.setAccessible(true); return m; }
    public static float invokeFloat(Object method, Object instance) throws Exception { return (float)((Method)method).invoke(instance); }
    public static boolean inputForward(Object v) { return ((Input)v).forward(); }
    public static boolean inputBackward(Object v) { return ((Input)v).backward(); }
    public static boolean inputLeft(Object v) { return ((Input)v).left(); }
    public static boolean inputRight(Object v) { return ((Input)v).right(); }
    public static boolean inputJump(Object v) { return ((Input)v).jump(); }
    public static boolean inputShift(Object v) { return ((Input)v).shift(); }
    public static boolean inputSprint(Object v) { return ((Input)v).sprint(); }
    public static Object input(boolean forward, boolean backward, boolean left, boolean right, boolean jump, boolean shift, boolean sprint) { return new Input(forward,backward,left,right,jump,shift,sprint); }
    public static boolean movePacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundMovePlayerPacket; }


    public static boolean nhGround(Object p) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).isOnGround(); }
    public static boolean nhHasPosition(Object p) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).hasPosition(); }
    public static double nhY(Object p) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).getY(0); }
    public static Object nhWithGround(Object packet, boolean ground) {
        var p = (net.minecraft.network.protocol.game.ServerboundMovePlayerPacket) packet;
        boolean collision = p.horizontalCollision();
        if (p instanceof net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.PosRot)
            return new net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.PosRot(p.getX(0), p.getY(0), p.getZ(0), p.getYRot(0), p.getXRot(0), ground, collision);
        if (p instanceof net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.Pos)
            return new net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.Pos(p.getX(0), p.getY(0), p.getZ(0), ground, collision);
        if (p instanceof net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.Rot)
            return new net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.Rot(p.getYRot(0), p.getXRot(0), ground, collision);
        return new net.minecraft.network.protocol.game.ServerboundMovePlayerPacket.StatusOnly(ground, collision);
    }
    public static Object nhSprintCommand(Object player, boolean start) {
        return new net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket((Entity) player, start
                ? net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket.Action.START_SPRINTING
                : net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket.Action.STOP_SPRINTING);
    }


    public static boolean nhExempt(Object player) {
        var p = (LivingEntity) player;
        var mode = Minecraft.getInstance().gameMode;
        return p.isInWater() || p.isInLava() || p.onClimbable() || p.isFallFlying() || p.isPassenger()
                || (p instanceof Player h && h.getAbilities().flying) || (mode != null && mode.isDestroying());
    }

    public static boolean nhWet(Object player) {
        var p = (Entity) player;
        return p.isInWater() || p.isSwimming();
    }


    private static float swModified(float base, double modifier) {
        return net.minecraft.util.Mth.clamp(1 - (1 - base) * (float) modifier, 0, 1);
    }





    public static Object swState(Object player) throws Exception {
        var p = (LocalPlayer) player;
        var motion = p.getDeltaMovement();
        var below = p.level().getBlockState(p.getBlockPosBelowThatAffectsMyMovement()).getBlock().getFriction();
        double air = p.getAttributeValue(net.minecraft.world.entity.ai.attributes.Attributes.AIR_DRAG_MODIFIER);
        double gravity = p.getGravity();
        if (motion.y <= 0 && p.hasEffect(net.minecraft.world.effect.MobEffects.SLOW_FALLING)) gravity = Math.min(gravity, .01);
        boolean exempt = p.isInWater() || p.isInLava() || p.onClimbable() || p.isFallFlying() || p.isPassenger()
                || p.getAbilities().flying || p.isSpectator() || p.noPhysics || p.isShiftKeyDown()
                || p.hasEffect(net.minecraft.world.effect.MobEffects.LEVITATION);
        return new double[] {p.getX(), p.getY(), p.getZ(), motion.x, motion.y, motion.z, p.onGround() ? 1 : 0,
            p.getSpeed() / (p.isSprinting() ? 1.3 : 1), scJumpPower(p),
            swModified(below, p.getAttributeValue(net.minecraft.world.entity.ai.attributes.Attributes.FRICTION_MODIFIER)),
            swModified(.91f, air), swModified(.98f, air), gravity, jumpDelayField().getInt(p),
            p.getBbWidth() / 2.0, p.getBbHeight(), p.maxUpStep(), p.isSprinting() ? 1 : 0, exempt ? 1 : 0,
            p.getYRot(), p.getXRot(),
            p.fallDistance, p.getAttributeValue(net.minecraft.world.entity.ai.attributes.Attributes.SAFE_FALL_DISTANCE),
            p.getAttributeValue(net.minecraft.world.entity.ai.attributes.Attributes.FALL_DAMAGE_MULTIPLIER),
            p.getHealth() + p.getAbsorptionAmount(), fallImmune(p) ? 1 : 0,
            p.currentImpulseImpactPos != null ? p.currentImpulseImpactPos.y : Double.NaN};
    }

    private static boolean fallImmune(LocalPlayer p) {
        var abilities = p.getAbilities();
        return abilities.mayfly || abilities.invulnerable || abilities.flying || p.isSpectator() || p.noPhysics
                || p.isInWater() || p.isInLava() || p.onClimbable() || p.isFallFlying() || p.isPassenger()
                || p.hasEffect(net.minecraft.world.effect.MobEffects.SLOW_FALLING)
                || p.hasEffect(net.minecraft.world.effect.MobEffects.LEVITATION);
    }



    public static Object swBoxes(Object player, double radius, double down, double up) {
        var p = (LocalPlayer) player;
        var level = p.level();
        var region = p.getBoundingBox().inflate(radius, 0, radius).expandTowards(0, -down, 0).expandTowards(0, up, 0);
        if (!level.hasChunksAt(net.minecraft.util.Mth.floor(region.minX), net.minecraft.util.Mth.floor(region.minZ),
                net.minecraft.util.Mth.floor(region.maxX), net.minecraft.util.Mth.floor(region.maxZ))) return null;
        var out = new double[6 * 256];
        int n = 0;
        for (var shape : level.getBlockCollisions(p, region))
            for (var box : shape.toAabbs()) {
                if (n + 6 > out.length) {
                    if (out.length >= 6 * 16384) return java.util.Arrays.copyOf(out, n);
                    out = java.util.Arrays.copyOf(out, out.length * 2);
                }
                out[n++] = box.minX; out[n++] = box.minY; out[n++] = box.minZ;
                out[n++] = box.maxX; out[n++] = box.maxY; out[n++] = box.maxZ;
            }
        return java.util.Arrays.copyOf(out, n);
    }
    public static boolean usePacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ServerboundUseItemPacket; }
    public static boolean positionPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ClientboundPlayerPositionPacket; }
    public static boolean motionPacket(Object p) { return p instanceof net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket; }
    public static int motionId(Object p) { return ((net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket)p).id(); }

    public static int velocityPacketKind(Object p) {
        if (p instanceof net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket) return 1;
        return p instanceof net.minecraft.network.protocol.game.ClientboundExplodePacket ? 2 : 0;
    }
    public static boolean explosionKnockback(Object p) {
        return ((net.minecraft.network.protocol.game.ClientboundExplodePacket)p).playerKnockback().isPresent();
    }

    public static double velocityHorizontal(Object raw) {
        Vec3 v;
        if (raw instanceof net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket p) v=p.movement();
        else v=((net.minecraft.network.protocol.game.ClientboundExplodePacket)raw).playerKnockback().orElse(Vec3.ZERO);
        return Math.hypot(v.x,v.z);
    }

    public static Object counterImpulseScale(Object raw, int hits, double horizontal, double vertical) {
        Vec3 v=(Vec3)raw;
        double explained=Math.pow(.6,Math.clamp(hits,1,5));
        double xz=Math.min(explained,Math.clamp(horizontal,0,1));
        return new Vec3(v.x*xz,v.y*Math.clamp(vertical,0,1),v.z*xz);
    }








    public static int counterImpulse(Object rawPlayer, Object rawTarget, int requested, double horizontal, double vertical) {
        var player=(LocalPlayer)rawPlayer;
        var target=(Entity)rawTarget;
        var connection=Minecraft.getInstance().getConnection();
        if (player == null || target == null || connection == null) return 0;

        Vec3 before=player.getDeltaMovement();
        int count=Math.clamp(requested,1,5);
        for (int i=0;i<count;i++) {
            Minecraft.getInstance().gameMode.attack(player,target);
            player.swing(InteractionHand.MAIN_HAND);
        }




        Vec3 after=player.getDeltaMovement();
        Vec3 expected=(Vec3)counterImpulseScale(before,count,horizontal,vertical);
        boolean alreadySlowed=Math.abs(after.x-expected.x)<1.0E-7 && Math.abs(after.z-expected.z)<1.0E-7;
        if (!alreadySlowed) player.setDeltaMovement(new Vec3(expected.x,after.y,expected.z));
        return count;
    }

    public static boolean terminalPacket(Object p) {
        return p instanceof net.minecraft.network.protocol.game.ClientboundStartConfigurationPacket
            || p instanceof net.minecraft.network.protocol.common.ClientboundDisconnectPacket;
    }


    @SuppressWarnings("unchecked")
    public static void replayPacket(Object packet, Object listener) {
        replay((net.minecraft.network.protocol.Packet<net.minecraft.network.PacketListener>)packet,
               (net.minecraft.network.PacketListener)listener);
    }
    private static <T extends net.minecraft.network.PacketListener> void replay(net.minecraft.network.protocol.Packet<T> p, T l) {
        if (!l.shouldHandleMessage(p)) return;
        try { p.handle(l); }
        catch (Exception error) {
            if (error instanceof net.minecraft.ReportedException reported
                    && reported.getCause() instanceof OutOfMemoryError) {
                throw net.minecraft.network.protocol.PacketUtils.makeReportedException(error, p, l);
            }
            l.onPacketError(p, error);
        }
    }
    public static boolean hasRotation(Object p) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).hasRotation(); }
    public static float packetYaw(Object p, float fallback) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).getYRot(fallback); }
    public static float packetPitch(Object p, float fallback) { return ((net.minecraft.network.protocol.game.ServerboundMovePlayerPacket)p).getXRot(fallback); }
    public static float useYaw(Object p) { return ((net.minecraft.network.protocol.game.ServerboundUseItemPacket)p).getYRot(); }
    public static float usePitch(Object p) { return ((net.minecraft.network.protocol.game.ServerboundUseItemPacket)p).getXRot(); }
    public static float positionYaw(Object p) { return ((net.minecraft.network.protocol.game.ClientboundPlayerPositionPacket)p).change().yRot(); }
    public static float positionPitch(Object p) { return ((net.minecraft.network.protocol.game.ClientboundPlayerPositionPacket)p).change().xRot(); }
    public static void model(Object state, float body, float yaw, float pitch) {
        var s = (net.minecraft.client.renderer.entity.state.LivingEntityRenderState)state;
        s.bodyRot = body; s.yRot = yaw; s.xRot = pitch;
    }
    public static void translate(Object pose, float x, float y, float z) { ((com.mojang.blaze3d.vertex.PoseStack)pose).translate(x,y,z); }
    public static void rotate(Object pose, float degrees, float x, float y, float z) { ((com.mojang.blaze3d.vertex.PoseStack)pose).mulPose(new org.joml.Quaternionf().fromAxisAngleDeg(x,y,z,degrees)); }
    public static Object loadClass(Object name) throws Exception { return Class.forName((String)name, false, GameAccess.class.getClassLoader()); }
    public static boolean classNotFound(Object error) { return error instanceof ClassNotFoundException; }
    public static Object publicMethod(Object type, Object name, Object parameters) throws Exception { return ((Class<?>)type).getMethod((String)name, (Class<?>[])parameters); }
    public static Object parameterTypes(int count) { return new Class<?>[count]; }
    public static Object arguments(int count) { return new Object[count]; }
    public static Object returnType(Object method) { return ((Method)method).getReturnType(); }
    public static Object invoke(Object method, Object receiver, Object args) throws Exception { return ((Method)method).invoke(receiver, (Object[])args); }
    public static Object constant(Object type, Object name) throws Exception { return ((Class<?>)type).getField((String)name).get(null); }
    public static boolean booleanValue(Object value) { return (boolean)value; }
    public static Object lower(Object text) { return ((String)text).toLowerCase(Locale.ROOT); }
    public static boolean whitespace(int c) { return Character.isWhitespace((char)c); }
    public static boolean control(int c) { return Character.isISOControl((char)c); }
    public static int compareNames(Object a, Object b) { return String.CASE_INSENSITIVE_ORDER.compare((String)a, (String)b); }
    public static Object path(Object text) { return Path.of((String)text); }
    public static Object resolve(Object path, Object name) { return ((Path)path).resolve((String)name); }
    public static boolean regularFile(Object path) { return Files.isRegularFile((Path)path); }
    public static Object read(Object path) throws Exception { return Files.readString((Path)path, java.nio.charset.StandardCharsets.UTF_8); }
    public static Object jsonParse(Object text) { return JsonParser.parseString((String)text).getAsJsonObject(); }
    public static Object jsonGet(Object root, Object name) { return ((JsonObject)root).get((String)name); }
    public static boolean jsonArray(Object value) { return ((JsonElement)value).isJsonArray(); }
    public static Object jsonEntries(Object value) { return ((JsonElement)value).getAsJsonArray(); }
    public static Object jsonString(Object value) { return ((JsonElement)value).getAsString(); }
    public static Object newJson() { return new JsonObject(); }
    public static Object newJsonArray() { return new JsonArray(); }
    public static void jsonVersion(Object root, int version) { ((JsonObject)root).addProperty("version", version); }
    public static void jsonAdd(Object entries, Object name) { ((JsonArray)entries).add((String)name); }
    public static void jsonPut(Object root, Object key, Object value) { ((JsonObject)root).add((String)key, (JsonElement)value); }
    public static Object jsonText(Object root) { return new GsonBuilder().setPrettyPrinting().create().toJson((JsonObject)root); }
    public static Object parent(Object path) { return ((Path)path).getParent(); }
    public static void directories(Object path) throws Exception { Files.createDirectories((Path)path); }
    public static Object tempFile(Object parent) throws Exception { return Files.createTempFile((Path)parent, "friends-", ".tmp"); }
    public static void write(Object path, Object text) throws Exception { Files.writeString((Path)path, (String)text, java.nio.charset.StandardCharsets.UTF_8); }
    public static void atomicMove(Object from, Object to) throws Exception { Files.move((Path)from, (Path)to, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING); }
    public static void replaceMove(Object from, Object to) throws Exception { Files.move((Path)from, (Path)to, StandardCopyOption.REPLACE_EXISTING); }
    public static boolean atomicUnsupported(Object error) { return error instanceof AtomicMoveNotSupportedException; }
    public static boolean runtimeException(Object error) { return error instanceof RuntimeException; }
    public static void deleteFile(Object path) throws Exception { Files.deleteIfExists((Path)path); }
    public static Object errorText(Object error) { return error.toString(); }


    public static Object serverAddress() {
        var server = Minecraft.getInstance().getCurrentServer();
        return server == null || server.ip == null ? "" : server.ip.toLowerCase(Locale.ROOT);
    }
    public static void sendCommand(Object command) { Minecraft.getInstance().getConnection().sendCommand((String)command); }
    public static Object systemChatText(Object p) {
        return p instanceof net.minecraft.network.protocol.game.ClientboundSystemChatPacket chat && !chat.overlay()
            ? chat.content().getString() : null;
    }
}
