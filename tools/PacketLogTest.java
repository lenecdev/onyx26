import dev.onyx.bridge.PacketLogAccess;
import com.google.gson.*;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.core.BlockPos;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.entity.PositionMoveRotation;
import net.minecraft.network.protocol.game.*;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.item.*;
import java.nio.file.*;
import java.util.*;

public class PacketLogTest {
    static class View extends net.minecraft.client.multiplayer.ClientLevel {
        net.minecraft.world.entity.Entity entity;
        View(){super(null,null,null,null,0,0,null,false,0,0);}
        @Override public net.minecraft.world.entity.Entity getEntity(int id){return entity!=null && entity.getId()==id?entity:null;}
    }
    static void check(boolean ok,String why) {if(!ok)throw new AssertionError(why);}
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var lookup=net.minecraft.data.registries.VanillaRegistries.createLookup();
        for(var components:net.minecraft.core.registries.BuiltInRegistries.DATA_COMPONENT_INITIALIZERS.build(lookup))components.apply();
        var field=sun.misc.Unsafe.class.getDeclaredField("theUnsafe");field.setAccessible(true);
        var unsafe=(sun.misc.Unsafe)field.get(null);
        var view=(View)unsafe.allocateInstance(View.class);
        view.entity=(net.minecraft.world.entity.Entity)unsafe.allocateInstance(net.minecraft.world.entity.decoration.ArmorStand.class);view.entity.setId(42);
        var relative=PacketLogAccess.plDescribe(new ClientboundMoveEntityPacket.Rot(42,(byte)64,(byte)-32,true),42,null,view);
        check(relative.get("yaw").getAsFloat()==90 && relative.get("pitch").getAsFloat()==-45,"Quantized body rotation decoded correctly");
        var head=PacketLogAccess.plDescribe(new ClientboundRotateHeadPacket(view.entity,(byte)32),42,null,view);
        check(head.get("head_yaw").getAsFloat()==45,"Head rotation captured independently");
        var swing=PacketLogAccess.plDescribe(new ClientboundAnimatePacket(view.entity,ClientboundAnimatePacket.SWING_MAIN_HAND),42,null,view);
        check(swing.get("meaning").getAsString().equals("swing_main_hand") && !swing.has("hit"),"Swing is not fabricated as an attack/hit");
        var data=new ClientboundSetEntityDataPacket(42,List.of(new net.minecraft.network.syncher.SynchedEntityData.DataValue<Byte>(8,net.minecraft.network.syncher.EntityDataSerializers.BYTE,(byte)1)));
        check(PacketLogAccess.plDescribe(data,42,null,view).getAsJsonArray("metadata").get(0).getAsJsonObject().get("value").getAsInt()==1,"Use-state metadata recorded");
        var type=lookup.lookupOrThrow(net.minecraft.core.registries.Registries.DAMAGE_TYPE).getOrThrow(net.minecraft.world.damagesource.DamageTypes.PLAYER_ATTACK);
        var hit=PacketLogAccess.plDescribe(new ClientboundDamageEventPacket(99,type,42,42,Optional.empty()),42,null,view);
        check(hit.get("victim_id").getAsInt()==99 && hit.get("cause_id").getAsInt()==42,"Server-reported damage attribution");
        var pos=new PositionMoveRotation(new Vec3(1,2,3),Vec3.ZERO,135.5f,-12f);
        var rotation=new ClientboundEntityPositionSyncPacket(42,pos,true);
        var row=PacketLogAccess.plDescribe(rotation,42,null,null);
        check(row.get("yaw").getAsFloat()==135.5f && row.get("pitch").getAsFloat()==-12f,"Exact transmitted rotation");
        check(row.get("scope").getAsString().equals("target"),"Target packet routing");
        check(PacketLogAccess.plDescribe(rotation,99,null,null)==null,"Other players filtered");
        var equipment=new ClientboundSetEquipmentPacket(42,List.of(com.mojang.datafixers.util.Pair.of(net.minecraft.world.entity.EquipmentSlot.MAINHAND,new ItemStack(Items.IRON_SWORD))));
        check(PacketLogAccess.plDescribe(equipment,42,null,null).has("equipment"),"Equipment recorded");
        var block=new ClientboundBlockUpdatePacket(BlockPos.ZERO,Blocks.STONE.defaultBlockState());
        var context=PacketLogAccess.plDescribe(block,42,null,null);
        check(context.get("scope").getAsString().equals("world_unattributed") && !context.has("entity_id"),"Block changes never fabricate a placer");
        check(PacketLogAccess.plDescribe(new ClientboundRemoveEntitiesPacket(42),42,null,null).get("removed").getAsBoolean(),"Removal event");
        var dir=Files.createTempDirectory("onyx-packetlog-test-");
        String invalid=String.valueOf(PacketLogAccess.plCommand(".packetlog start ../escape",dir.toString()));
        check(invalid.startsWith("Usage") && !PacketLogAccess.plActive(),"Names cannot become filesystem paths");
        String start=String.valueOf(PacketLogAccess.plCommand(".packetlog start TestPlayer",dir.toString()));
        check(start.startsWith("Packet log started") && PacketLogAccess.plActive(),"Start command");
        check(String.valueOf(PacketLogAccess.plCommand(".packetlog start Other",dir.toString())).contains("already"),"Second start cannot overwrite active session");
        PacketLogAccess.plPacket(block);PacketLogAccess.plPacket(block);
        PacketLogAccess.plPacket(new ClientboundBlockUpdatePacket(BlockPos.ZERO,Blocks.STONE.defaultBlockState()));
        check(String.valueOf(PacketLogAccess.plCommand(".packetlog status",dir.toString())).contains("recording TestPlayer"),"Status");
        String stopped=String.valueOf(PacketLogAccess.plCommand(".packetlog stop",dir.toString()));
        check(stopped.startsWith("Packet log stopped") && !PacketLogAccess.plActive(),"Stop flushes and joins writer");
        Path file;
        try(var files=Files.walk(dir)){file=files.filter(p->p.getFileName().toString().endsWith(".jsonl")).findFirst().orElseThrow();}
        var lines=Files.readAllLines(file).stream().map(s->JsonParser.parseString(s).getAsJsonObject()).toList();
        check(lines.getFirst().get("event").getAsString().equals("session_start"),"Header saved");
        check(lines.stream().filter(v->v.get("event").getAsString().equals("received_packet")).count()==2,"Distinct identical packets kept; replays deduplicated");
        check(lines.getLast().get("event").getAsString().equals("log_closed") && lines.getLast().get("dropped").getAsLong()==0,"Complete capture footer");
        PacketLogAccess.plCommand(".packetlog start TestPlayer",dir.toString());
        PacketLogAccess.plPacket(new ClientboundBundlePacket(List.of(new ClientboundBlockUpdatePacket(BlockPos.ZERO,Blocks.STONE.defaultBlockState()),new ClientboundBlockUpdatePacket(BlockPos.ZERO,Blocks.DIRT.defaultBlockState()))));
        PacketLogAccess.plClose();
        try(var files=Files.walk(dir)){check(files.filter(p->p.getFileName().toString().endsWith(".jsonl")).count()==2,"New capture preserves previous file");}
        try(var files=Files.walk(dir)) {
            Path second=files.filter(p->p.getFileName().toString().endsWith(".jsonl") && !p.equals(file)).findFirst().orElseThrow();
            check(Files.readAllLines(second).stream().map(JsonParser::parseString).map(JsonElement::getAsJsonObject)
                .filter(v->v.get("event").getAsString().equals("received_packet")).count()==3,"Bundled packets included");
        }
        try(var files=Files.walk(dir)){for(var p:files.sorted(Comparator.reverseOrder()).toList())Files.delete(p);}
        System.out.println("PASS: packet log command, rotation/target filtering, unassigned block context, deduplication, JSONL writing, stop/flush and restart");
    }
}
