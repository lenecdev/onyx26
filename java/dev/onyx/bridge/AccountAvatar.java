package dev.onyx.bridge;

import com.google.gson.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.Base64;
import javax.imageio.ImageIO;
import javax.imageio.ImageReader;


public final class AccountAvatar {
    private static volatile HttpURLConnection connection;
    private AccountAvatar() {}
    private static byte[] read(String url) throws IOException {
        HttpURLConnection c = (HttpURLConnection)URI.create(url).toURL().openConnection(AccountProxy.sessionProxy());
        connection = c;
        try {
            c.setConnectTimeout(5000); c.setReadTimeout(5000); c.setInstanceFollowRedirects(false);
            if (c.getResponseCode() != 200) throw new IOException("Skin request failed");
            try (InputStream in = c.getInputStream()) {
                byte[] bytes = in.readNBytes(1024*1024+1);
                if (bytes.length > 1024*1024) throw new IOException("Skin response too large");
                return bytes;
            }
        } finally { connection = null; c.disconnect(); }
    }
    public static String load(String uuid) throws IOException {
        String id = uuid.replace("-", "");
        if (!id.matches("[0-9a-fA-F]{32}")) return "";
        JsonObject profile = JsonParser.parseString(new String(read(
            "https://sessionserver.mojang.com/session/minecraft/profile/"+id),StandardCharsets.UTF_8)).getAsJsonObject();
        if (!profile.has("properties")) return "";
        String url = "";
        for (JsonElement element : profile.getAsJsonArray("properties")) {
            JsonObject p = element.getAsJsonObject();
            if (!p.get("name").getAsString().equals("textures")) continue;
            JsonObject textures = JsonParser.parseString(new String(Base64.getDecoder().decode(p.get("value").getAsString()),
                StandardCharsets.UTF_8)).getAsJsonObject().getAsJsonObject("textures");
            if (textures.has("SKIN")) url = textures.getAsJsonObject("SKIN").get("url").getAsString();
        }
        if (url.isEmpty()) return "";
        URI uri = URI.create(url);
        if (!"textures.minecraft.net".equals(uri.getHost()) || uri.getPort() != -1 || uri.getUserInfo() != null
                || !uri.getPath().matches("/texture/[a-fA-F0-9]{1,128}")) return "";
        byte[] png = read("https://textures.minecraft.net"+uri.getPath());

        try (var stream = new javax.imageio.stream.MemoryCacheImageInputStream(new ByteArrayInputStream(png))) {
            var readers = ImageIO.getImageReaders(stream);
            if (!readers.hasNext()) return "";
            ImageReader reader = readers.next();
            try {
                reader.setInput(stream);
                if (reader.getWidth(0) != 64 || (reader.getHeight(0) != 32 && reader.getHeight(0) != 64)) return "";
                var image = reader.read(0);
                StringBuilder pixels = new StringBuilder(1024);

                for (int layer=0;layer<2;++layer) for (int y=0;y<8;++y) for (int x=0;x<8;++x)
                    pixels.append(String.format(java.util.Locale.ROOT,"%08x",image.getRGB((layer==0 ? 8 : 40)+x,8+y)));
                return pixels.toString();
            } finally { reader.dispose(); }
        }
    }
    public static void cancel() { HttpURLConnection c = connection; if (c != null) c.disconnect(); }
}
