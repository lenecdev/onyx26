package dev.onyx.bridge;

import com.google.gson.*;
import net.minecraft.client.Minecraft;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.PositionMoveRotation;
import net.minecraft.world.item.ItemStack;
import net.minecraft.core.BlockPos;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.network.protocol.game.*;
import java.nio.file.*;
import java.nio.charset.StandardCharsets;
import java.io.*;
import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.*;
import java.lang.ref.WeakReference;
import java.util.concurrent.*;


public class PacketLogAccess extends AimbotAccess {
    protected PacketLogAccess() {}
    private static volatile boolean active,closing;
    private static volatile String failure="";
    private static volatile long written;
    private static ArrayBlockingQueue<String> queue;
    private static Thread writer;
    private static final java.util.concurrent.atomic.AtomicLong queuedBytes=new java.util.concurrent.atomic.AtomicLong();
    private static Path directory;
    private static String targetName="";
    private static UUID targetUuid;
    private static int targetId=-1,sampledId=-2,worldSerial,tick;
    private static Object lastWorld;
    private static long started,sequence,dropped;
    private static String lastUse="";
    private static final LinkedHashMap<Integer,WeakReference<Object>> seen=new LinkedHashMap<>();
    private static final long PART_BYTES=128L*1024*1024;

    private static JsonObject event(String kind) {
        var row=new JsonObject();row.addProperty("event",kind);
        row.addProperty("seq",++sequence);row.addProperty("elapsed_ns",System.nanoTime()-started);
        row.addProperty("client_tick",tick);row.addProperty("world",worldSerial);
        row.addProperty("watched_player",targetName);if(targetUuid!=null)row.addProperty("watched_uuid",targetUuid.toString());
        row.addProperty("tracked_entity_id",targetId);return row;
    }
    private static void finite(JsonElement value) {
        if(value.isJsonObject())for(var field:value.getAsJsonObject().entrySet()) {
            var child=field.getValue();
            if(child.isJsonPrimitive() && child.getAsJsonPrimitive().isNumber() && !Double.isFinite(child.getAsDouble()))field.setValue(JsonNull.INSTANCE);
            else finite(child);
        } else if(value.isJsonArray())for(int i=0;i<value.getAsJsonArray().size();i++) {
            var child=value.getAsJsonArray().get(i);
            if(child.isJsonPrimitive() && child.getAsJsonPrimitive().isNumber() && !Double.isFinite(child.getAsDouble()))value.getAsJsonArray().set(i,JsonNull.INSTANCE);
            else finite(child);
        }
    }
    private static void emit(JsonObject row) {
        finite(row);String line=row.toString();int bytes=line.getBytes(StandardCharsets.UTF_8).length+1;
        if(queuedBytes.addAndGet(bytes)>16L*1024*1024 || !queue.offer(line)) {
            queuedBytes.addAndGet(-bytes);
            dropped++;failure="Log queue overflow; recording stopped (not a complete capture).";active=false;closing=true;
        }
    }
    private static BufferedWriter openPart(Path path,int part) throws IOException {
        return Files.newBufferedWriter(path.resolve(String.format(java.util.Locale.ROOT,"events-%04d.jsonl",part)),StandardCharsets.UTF_8,StandardOpenOption.CREATE_NEW,StandardOpenOption.WRITE);
    }
    private static void writeLoop(BufferedWriter initial,ArrayBlockingQueue<String> pending,Path path) {
        BufferedWriter out=initial;int part=1;long bytes=0,flushAt=System.nanoTime();
        try {
            while(!closing || !pending.isEmpty()) {
                String line=pending.poll(200,TimeUnit.MILLISECONDS);
                if(line!=null) {
                    int size=line.getBytes(StandardCharsets.UTF_8).length+1;queuedBytes.addAndGet(-size);
                    out.write(line);out.newLine();written++;bytes+=size;
                    if(bytes>=PART_BYTES) {out.close();out=openPart(path,++part);bytes=0;}
                }
                if(System.nanoTime()-flushAt>1_000_000_000L) {out.flush();flushAt=System.nanoTime();}
            }
            var end=new JsonObject();end.addProperty("event","log_closed");end.addProperty("records",written);
            end.addProperty("dropped",dropped);end.addProperty("error",failure);out.write(end.toString());out.newLine();
        } catch(Throwable error) {failure=error.getClass().getSimpleName()+": "+error.getMessage();active=false;closing=true;}
        finally {try {out.close();}catch(IOException error){failure=error.toString();}active=false;}
    }
    public static synchronized Object plCommand(Object raw,Object root) {
        String[] words=String.valueOf(raw).strip().split("\\s+");
        if(words.length==2 && words[1].equalsIgnoreCase("stop"))return plStop();
        if(words.length==2 && words[1].equalsIgnoreCase("status"))
            return (active?"Packet log recording "+targetName:"Packet log stopped")+"; records="+written+"; "+(directory==null?"":directory)+(!failure.isEmpty()?"; "+failure:"");
        if(words.length!=3 || !words[1].equalsIgnoreCase("start") || !words[2].matches("[A-Za-z0-9_]{1,16}"))
            return "Usage: .packetlog start <player> | .packetlog stop | .packetlog status";
        if(writer!=null && writer.isAlive())return "Packet log already active or finishing. Use .packetlog stop first.";
        try {
            targetName=words[2];targetUuid=null;targetId=-1;sampledId=-2;lastWorld=null;lastUse="";worldSerial=tick=0;
            sequence=dropped=written=0;queuedBytes.set(0);started=System.nanoTime();failure="";closing=false;seen.clear();
            String stamp=DateTimeFormatter.ofPattern("uuuuMMdd-HHmmss-SSS").format(LocalDateTime.now());
            directory=Path.of(String.valueOf(root)).resolve("packetlogs").resolve(stamp+"-"+targetName+"-"+UUID.randomUUID().toString().substring(0,8));
            Files.createDirectories(directory);var out=openPart(directory,1);
            queue=new ArrayBlockingQueue<>(8192);
            var header=event("session_start");header.addProperty("format",1);header.addProperty("started_utc",Instant.now().toString());
            header.addProperty("scope","client-visible received play packets; selected-player details and unassigned world context");
            header.addProperty("time_source","client game-thread delivery, not wire timestamps");
            header.addProperty("limitations","Remote outgoing packets are unavailable. Swing is not proof of a hit. Block updates carry no placer identity. State samples are not original input.");
            emit(header);active=true;
            writer=new Thread(()->writeLoop(out,queue,directory),"Onyx packet log writer");writer.setDaemon(true);writer.start();
            plTick();return failure.isEmpty()?"Packet log started for "+targetName+(targetId<0?" (waiting for visible player)":"")+" (client-visible only): "+directory:"Packet log stopped: "+failure;
        } catch(Throwable error) {active=false;closing=true;failure=error.toString();return "Packet log failed: "+failure;}
    }
    public static synchronized Object plStop() {
        if(writer==null)return "Packet log is not running.";
        active=false;closing=true;lastWorld=null;seen.clear();
        try {writer.join(2000);}catch(InterruptedException error){Thread.currentThread().interrupt();}
        return (writer.isAlive()?"Packet log finishing":"Packet log stopped")+": "+directory+"; records="+written
            +(failure.isEmpty()?"":"; "+failure);
    }
    public static boolean plActive() {if(!active)lastWorld=null;return active;}
    public static void plClose() {if(writer!=null)plStop();}
    private static Player resolve() {
        var mc=Minecraft.getInstance();if(mc==null || mc.level==null)return null;
        for(var player:mc.level.players()) {
            if(targetUuid!=null?targetUuid.equals(player.getUUID()):targetName.equalsIgnoreCase(player.getGameProfile().name())) {
                targetUuid=player.getUUID();return player;
            }
        }
        return null;
    }
    private static JsonObject item(ItemStack stack) {
        var row=new JsonObject();row.addProperty("item",BuiltInRegistries.ITEM.getKey(stack.getItem()).toString());row.addProperty("count",stack.getCount());return row;
    }
    public static void plTick() {
        if(!active) {lastWorld=null;return;}
        try {
            tick++;var mc=Minecraft.getInstance();Object world=mc==null?null:mc.level;
            if(world!=lastWorld) {lastWorld=world;worldSerial++;targetId=-1;sampledId=-2;lastUse="";seen.clear();emit(event("world_boundary"));}
            var player=resolve();int id=player==null?-1:player.getId();
            targetId=id;
            if(id!=sampledId) {sampledId=id;lastUse="";emit(event(id<0?"target_absent":"target_acquired"));}
            if(player==null)return;
            var state=event("observed_state");state.addProperty("source","client_entity_sample");
            state.addProperty("x",player.getX());state.addProperty("y",player.getY());state.addProperty("z",player.getZ());
            state.addProperty("yaw",player.getYRot());state.addProperty("pitch",player.getXRot());state.addProperty("head_yaw",player.getYHeadRot());
            state.addProperty("on_ground",player.onGround());state.addProperty("sprinting",player.isSprinting());state.addProperty("crouching",player.isCrouching());
            state.addProperty("using_item",player.isUsingItem());state.addProperty("blocking",player.isBlocking());state.addProperty("hurt_ticks",player.hurtTime);
            state.add("main_hand",item(player.getMainHandItem()));state.add("off_hand",item(player.getOffhandItem()));emit(state);
            String use=player.isUsingItem()+":"+player.isBlocking()+":"+player.getUsedItemHand();
            if(!use.equals(lastUse)) {
                lastUse=use;var row=event("observed_use_state");row.addProperty("using_item",player.isUsingItem());row.addProperty("blocking",player.isBlocking());
                row.addProperty("hand",player.getUsedItemHand().toString());row.addProperty("source","client_entity_sample");emit(row);
            }
        } catch(Throwable error) {failure="State logging failed: "+error;active=false;closing=true;}
    }
    private static void position(JsonObject row,PositionMoveRotation value) {
        row.addProperty("x",value.position().x);row.addProperty("y",value.position().y);row.addProperty("z",value.position().z);
        row.addProperty("yaw",value.yRot());row.addProperty("pitch",value.xRot());
    }
    private static void block(JsonObject row,BlockPos pos,net.minecraft.world.level.block.state.BlockState state) {
        row.addProperty("x",pos.getX());row.addProperty("y",pos.getY());row.addProperty("z",pos.getZ());
        row.addProperty("block",BuiltInRegistries.BLOCK.getKey(state.getBlock()).toString());row.addProperty("state",state.toString());
    }

    public static JsonObject plDescribe(Object packet,int watched,UUID uuid,net.minecraft.world.level.Level level) {
        var row=new JsonObject();row.addProperty("packet",packet.getClass().getSimpleName());row.addProperty("packet_class",packet.getClass().getName());row.addProperty("scope","context");
        int id=-1;boolean entityPacket=false,related=false;
        if(packet instanceof ClientboundMoveEntityPacket p) {
            entityPacket=true;var entity=level==null?null:p.getEntity(level);id=entity==null?-1:entity.getId();
            row.addProperty("has_rotation",p.hasRotation());row.addProperty("has_position",p.hasPosition());
            if(p.hasRotation()){row.addProperty("yaw",p.getYRot());row.addProperty("pitch",p.getXRot());row.addProperty("rotation_source","server_packet");}
            if(p.hasPosition()){row.addProperty("dx_raw",p.getXa());row.addProperty("dy_raw",p.getYa());row.addProperty("dz_raw",p.getZa());row.addProperty("position_units_per_block",4096);}
            row.addProperty("on_ground",p.isOnGround());
        } else if(packet instanceof ClientboundRotateHeadPacket p) {
            entityPacket=true;var entity=level==null?null:p.getEntity(level);id=entity==null?-1:entity.getId();row.addProperty("head_yaw",p.getYHeadRot());
        } else if(packet instanceof ClientboundEntityPositionSyncPacket p) {entityPacket=true;id=p.id();position(row,p.values());row.addProperty("on_ground",p.onGround());
        } else if(packet instanceof ClientboundTeleportEntityPacket p) {entityPacket=true;id=p.id();position(row,p.change());row.addProperty("relative_flags",p.relatives().toString());row.addProperty("on_ground",p.onGround());
        } else if(packet instanceof ClientboundAddEntityPacket p) {
            entityPacket=true;id=p.getId();related=uuid!=null && uuid.equals(p.getUUID());
            row.addProperty("uuid",p.getUUID().toString());row.addProperty("x",p.getX());row.addProperty("y",p.getY());row.addProperty("z",p.getZ());
            row.addProperty("yaw",p.getYRot());row.addProperty("pitch",p.getXRot());row.addProperty("head_yaw",p.getYHeadRot());
        } else if(packet instanceof ClientboundAnimatePacket p) {entityPacket=true;id=p.getId();row.addProperty("animation",p.getAction());
            row.addProperty("meaning",p.getAction()==ClientboundAnimatePacket.SWING_MAIN_HAND?"swing_main_hand":p.getAction()==ClientboundAnimatePacket.SWING_OFF_HAND?"swing_off_hand":"animation_event");
        } else if(packet instanceof ClientboundSetEntityDataPacket p) {
            entityPacket=true;id=p.id();var values=new JsonArray();
            for(var value:p.packedItems()) {var entry=new JsonObject();entry.addProperty("index",value.id());Object v=value.value();
                if(v instanceof Number n)entry.addProperty("value",n);else if(v instanceof Boolean b)entry.addProperty("value",b);
                else entry.addProperty("value_type",v==null?"null":v.getClass().getSimpleName());values.add(entry);}
            row.add("metadata",values);
        } else if(packet instanceof ClientboundSetEquipmentPacket p) {
            entityPacket=true;id=p.getEntity();var equipment=new JsonObject();for(var slot:p.getSlots())equipment.add(slot.getFirst().toString(),item(slot.getSecond()));row.add("equipment",equipment);
        } else if(packet instanceof ClientboundDamageEventPacket p) {
            entityPacket=true;id=p.entityId();related=watched>=0 && (p.sourceCauseId()==watched || p.sourceDirectId()==watched);
            row.addProperty("victim_id",p.entityId());row.addProperty("cause_id",p.sourceCauseId());row.addProperty("direct_id",p.sourceDirectId());row.addProperty("damage_type",p.sourceType().unwrapKey().map(k->k.identifier().toString()).orElse("unknown"));
        } else if(packet instanceof ClientboundHurtAnimationPacket p) {entityPacket=true;id=p.id();row.addProperty("hurt_yaw",p.yaw());
        } else if(packet instanceof ClientboundSetEntityMotionPacket p) {entityPacket=true;id=p.id();row.addProperty("vx",p.movement().x);row.addProperty("vy",p.movement().y);row.addProperty("vz",p.movement().z);
        } else if(packet instanceof ClientboundEntityEventPacket p) {entityPacket=true;var entity=level==null?null:p.getEntity(level);id=entity==null?-1:entity.getId();row.addProperty("entity_event",p.getEventId());
        } else if(packet instanceof ClientboundRemoveEntitiesPacket p) {entityPacket=true;id=watched;related=watched>=0 && p.getEntityIds().contains(watched);if(!related)return null;row.addProperty("removed",true);
        } else if(packet instanceof ClientboundBlockDestructionPacket p) {entityPacket=true;id=p.getId();row.addProperty("progress",p.getProgress());row.addProperty("x",p.getPos().getX());row.addProperty("y",p.getPos().getY());row.addProperty("z",p.getPos().getZ());
        } else if(packet instanceof ClientboundBlockUpdatePacket p) {row.addProperty("scope","world_unattributed");block(row,p.getPos(),p.getBlockState());
        } else if(packet instanceof ClientboundSectionBlocksUpdatePacket p) {
            row.addProperty("scope","world_unattributed");var updates=new JsonArray();p.runUpdates((pos,state)->{var entry=new JsonObject();block(entry,pos,state);updates.add(entry);});row.add("updates",updates);
        } else row.addProperty("payload","not_recorded");
        if(entityPacket) {if(!related && (watched<0 || id!=watched))return null;row.addProperty("scope","target");row.addProperty("entity_id",id);}
        return row;
    }
    public static void plPacket(Object packet) {
        if(!active || packet==null)return;
        try {
            int identity=System.identityHashCode(packet);var old=seen.get(identity);if(old!=null && old.get()==packet)return;
            seen.put(identity,new WeakReference<>(packet));if(seen.size()>4096)seen.remove(seen.keySet().iterator().next());
            var mc=Minecraft.getInstance();var player=resolve();int watched=targetId;
            if(player!=null){targetId=watched=player.getId();targetUuid=player.getUUID();}
            else if(!(packet instanceof ClientboundRemoveEntitiesPacket))targetId=watched=-1;
            if(packet instanceof ClientboundAddEntityPacket spawn && mc!=null && mc.getConnection()!=null) {
                var info=mc.getConnection().getPlayerInfo(spawn.getUUID());
                if(info!=null && (targetUuid!=null?targetUuid.equals(spawn.getUUID()):targetName.equalsIgnoreCase(info.getProfile().name()))) {
                    targetUuid=spawn.getUUID();targetId=watched=spawn.getId();
                }
            }
            var details=plDescribe(packet,watched,targetUuid,mc==null?null:mc.level);if(details==null)return;
            var row=event("received_packet");for(var field:details.entrySet())row.add(field.getKey(),field.getValue());emit(row);
            if(packet instanceof net.minecraft.network.protocol.BundlePacket<?> bundle)
                for(var child:bundle.subPackets())plPacket(child);
        } catch(Throwable error) {failure="Packet logging failed: "+error;active=false;closing=true;}
    }
}
