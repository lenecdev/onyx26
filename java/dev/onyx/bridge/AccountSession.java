package dev.onyx.bridge;

import com.mojang.authlib.GameProfile;
import com.mojang.authlib.minecraft.UserApiService;
import com.mojang.authlib.yggdrasil.*;
import com.mojang.realmsclient.client.RealmsClient;
import com.mojang.realmsclient.gui.RealmsDataFetcher;
import java.lang.reflect.*;
import java.net.Proxy;
import java.util.*;
import java.util.concurrent.CompletableFuture;
import net.minecraft.client.*;
import net.minecraft.client.gui.screens.social.*;
import net.minecraft.client.multiplayer.ProfileKeyPairManager;
import net.minecraft.client.multiplayer.chat.report.*;
import net.minecraft.client.telemetry.ClientTelemetryManager;
import net.minecraft.server.Services;


public final class AccountSession {
    private static final String[] NAMES = {"user", "userApiService", "userPropertiesFuture", "profileFuture",
        "profileKeyPairManager", "proxy", "services"};
    private AccountSession() {}
    private static Field field(Class<?> type, String name) throws ReflectiveOperationException {
        Field f = type.getDeclaredField(name); f.setAccessible(true); return f;
    }
    public static Object[] snapshot() throws ReflectiveOperationException {
        Minecraft mc = Minecraft.getInstance(); Object[] values = new Object[NAMES.length];
        for (int i=0; i<NAMES.length; ++i) values[i] = field(Minecraft.class,NAMES[i]).get(mc);
        return values;
    }

    public static Object[] prepare(String name, String id, String token, String xuid, String clientId,
                                   boolean offline) throws Exception {
        Minecraft mc = Minecraft.getInstance();
        User user = new User(name, UUID.fromString(id), token,
            xuid.isEmpty() ? Optional.empty() : Optional.of(xuid),
            clientId.isEmpty() ? Optional.empty() : Optional.of(clientId));
        Proxy proxy = AccountProxy.sessionProxy();
        YggdrasilAuthenticationService auth = new YggdrasilAuthenticationService(proxy);
        UserApiService api = offline ? UserApiService.OFFLINE : auth.createUserApiService(token);


        var properties = offline ? UserApiService.OFFLINE_PROPERTIES
            : new UserApiService.UserProperties(Set.of(), Map.of());
        Services old = mc.services();
        Services services = new Services(auth.createMinecraftSessionService(), auth.getServicesKeySet(),
            auth.createProfileRepository(), old.nameToIdCache(), old.profileResolver());
        ProfileResult profile = new ProfileResult(new GameProfile(user.getProfileId(), name));
        return new Object[]{user, api, CompletableFuture.completedFuture(properties),
            CompletableFuture.completedFuture(profile), offline ? ProfileKeyPairManager.EMPTY_KEY_MANAGER
            : ProfileKeyPairManager.create(api, user, mc.gameDirectory.toPath()), proxy, services};
    }

    public static Object properties(Object[] values) throws Exception {
        return ((UserApiService)values[1]).fetchProperties();
    }
    public static Object profile(Object[] values) {
        return ((Services)values[6]).sessionService().fetchProfile(((User)values[0]).getProfileId(), true);
    }
    public static void metadata(Object[] values, Object properties, Object profile) throws Exception {
        Minecraft mc = Minecraft.getInstance();
        Field propertiesField = field(Minecraft.class,"userPropertiesFuture");
        Field profileField = field(Minecraft.class,"profileFuture");
        Field telemetryField = field(Minecraft.class,"telemetryManager");
        var propertiesFuture = properties == null ? null
            : CompletableFuture.completedFuture((UserApiService.UserProperties)properties);
        var profileFuture = profile == null ? null : CompletableFuture.completedFuture((ProfileResult)profile);


        mc.execute(() -> {
            if (mc.getUser() != values[0]) return;
            try {
                if (propertiesFuture != null) {
                    propertiesField.set(mc,propertiesFuture);


                    mc.getPlayerSocialManager().setFriendListEnabled(mc.friendsEnabled());
                    mc.getPlayerSocialManager().setAllowFriendRequests(mc.allowFriendRequests());
                    var oldTelemetry = mc.getTelemetryManager();
                    telemetryField.set(mc,new ClientTelemetryManager(mc,(UserApiService)values[1],(User)values[0]));
                    oldTelemetry.close();
                }
                if (profileFuture != null) profileField.set(mc,profileFuture);
            } catch (IllegalAccessException e) {
                throw new IllegalStateException("Could not install account metadata fields",e);
            }
        });
    }

    public static void install(Object[] values) throws Exception {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread() || mc.level != null || !(mc.gui.screen() instanceof MenuScreen))
            throw new IllegalStateException("Return to the Onyx home screen before switching accounts");
        String[] extra = {"playerSocialManager", "remoteFriendListUpdateHandler", "telemetryManager",
            "reportingContext", "realmsDataFetcher"};
        Field[] fields = new Field[NAMES.length + extra.length]; Object[] previous = new Object[fields.length];
        for (int i=0; i<fields.length; ++i) {
            fields[i] = field(Minecraft.class, i < NAMES.length ? NAMES[i] : extra[i-NAMES.length]);
            previous[i] = fields[i].get(mc);
        }
        Field realms = field(RealmsClient.class, "realmsClientInstance"); Object oldRealms = realms.get(null);
        User user = (User)values[0]; UserApiService api = (UserApiService)values[1];
        var auth = new YggdrasilAuthenticationService((Proxy)values[5]);
        var friends = auth.createFriendsService(user.getAccessToken());
        var remote = new RemoteFriendListUpdateHandler(friends, mc);
        ClientTelemetryManager telemetry = null;
        try {

            for (int i=0; i<NAMES.length; ++i) fields[i].set(mc, values[i]);
            var social = new PlayerSocialManager(mc, api, friends, remote);
            telemetry = new ClientTelemetryManager(mc, api, user);
            realms.set(null, null);
            Object[] replacement = {social, remote, telemetry,
                ReportingContext.create(ReportEnvironment.local(), api), new RealmsDataFetcher(RealmsClient.getOrCreate(mc))};
            for (int i=0; i<extra.length; ++i) fields[NAMES.length+i].set(mc,replacement[i]);
            if (social.isFriendListEnabled()) remote.start();
        } catch (Exception e) {
            for (int i=0; i<fields.length; ++i) fields[i].set(mc,previous[i]);
            realms.set(null,oldRealms); remote.close(); if (telemetry != null) telemetry.close();
            throw e;
        }
        ((RemoteFriendListUpdateHandler)previous[NAMES.length+1]).close();
        ((ClientTelemetryManager)previous[NAMES.length+2]).close();
        mc.updateTitle();
    }
}
