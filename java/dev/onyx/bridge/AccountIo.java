package dev.onyx.bridge;

import com.google.gson.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import net.minecraft.client.Minecraft;
import net.minecraft.util.Util;


public final class AccountIo {
    private static volatile HttpURLConnection request;
    private static ServerSocket callback;
    private static final Gson JSON = new GsonBuilder().setPrettyPrinting().create();
    private AccountIo() {}

    public static String invoke(String op, String[] a) throws Exception {
        return switch (op) {
            case "quote" -> new JsonPrimitive(a[0]).toString();
            case "field" -> field(a[0], a[1]);
            case "size" -> Integer.toString(JsonParser.parseString(a[0]).getAsJsonArray().size());
            case "encode" -> URLEncoder.encode(a[0], StandardCharsets.UTF_8);
            case "uuid" -> UUID.nameUUIDFromBytes(a[0].getBytes(StandardCharsets.UTF_8)).toString();
            case "normalizeUuid" -> normalizeUuid(a[0]);
            case "random" -> {
                byte[] bytes = new byte[32]; new SecureRandom().nextBytes(bytes);
                yield Base64.getUrlEncoder().withoutPadding().encodeToString(bytes);
            }
            case "sha256" -> Base64.getUrlEncoder().withoutPadding().encodeToString(
                MessageDigest.getInstance("SHA-256").digest(a[0].getBytes(StandardCharsets.US_ASCII)));
            case "request" -> request(a);
            case "head" -> AccountAvatar.load(a[0]);
            case "read" -> {
                Path path = Path.of(a[0]);
                if (!Files.exists(path)) yield "";
                if (Files.size(path) > 8 * 1024 * 1024) throw new IOException("Account file is too large");
                String text = Files.readString(path);
                if (text.isBlank()) throw new IOException("Account file is empty");
                yield text;
            }
            case "write" -> { write(a[0], a[1]); yield ""; }
            case "listen" -> { listen(); yield ""; }
            case "poll" -> poll(a[0]);
            case "closeCallback" -> { closeCallback(); yield ""; }
            case "open" -> { Util.getPlatform().openUri(a[0]); yield ""; }
            case "sessionName" -> Minecraft.getInstance().getUser().getName();
            case "clipboardGet" -> Minecraft.getInstance().keyboardHandler.getClipboard();
            case "clipboardSet" -> { Minecraft.getInstance().keyboardHandler.setClipboard(a[0]); yield ""; }
            case "proxy" -> { AccountProxy.configure(a[0]); yield ""; }
            default -> throw new IllegalArgumentException("Unknown account I/O operation");
        };
    }

    public static String failure(Throwable error) {
        String fallback = "unexpected";
        for (int depth = 0; error != null && depth < 8; ++depth, error = error.getCause()) {
            if (error instanceof com.mojang.authlib.exceptions.MinecraftClientHttpException http)
                return "http:" + http.getStatus();
            if (error instanceof com.mojang.authlib.exceptions.UserBannedException) return "banned";
            if (error instanceof com.mojang.authlib.exceptions.ForcedUsernameChangeException) return "rename";
            if (error instanceof com.mojang.authlib.exceptions.InsufficientPrivilegesException) return "privileges";
            if (error instanceof com.mojang.authlib.exceptions.InvalidCredentialsException) fallback = "credentials";
            if (error instanceof SocketTimeoutException) return "timeout";
            if (error instanceof UnknownHostException) return "dns";
            if (error instanceof ConnectException) return "connect";
            if (error instanceof javax.net.ssl.SSLException) return "tls";
            if (error instanceof java.nio.file.AccessDeniedException) return "permission";
            if (error instanceof BindException) return "bind";
            if (error instanceof ReflectiveOperationException || error instanceof LinkageError) return "mapping";
            if (error instanceof JsonParseException) return "json";
            if (error instanceof com.mojang.authlib.exceptions.AuthenticationUnavailableException) fallback = "unavailable";
            else if (error instanceof IOException) fallback = "io";
            else if (error instanceof IllegalArgumentException) fallback = "argument";
            else if (error instanceof NullPointerException) fallback = "missing";
            else if (error instanceof IllegalStateException) fallback = "state";
        }
        return fallback;
    }
    private static String normalizeUuid(String value) {
        String s = value.replace("-", "");
        if (!s.matches("[0-9a-fA-F]{32}")) throw new IllegalArgumentException("Invalid profile UUID");
        return UUID.fromString(s.substring(0,8)+"-"+s.substring(8,12)+"-"+s.substring(12,16)
            +"-"+s.substring(16,20)+"-"+s.substring(20)).toString();
    }
    private static String field(String text, String path) {
        JsonElement value = JsonParser.parseString(text);
        for (String key : path.split("/")) {
            if (value == null || value.isJsonNull()) return "";
            if (value.isJsonObject()) value = value.getAsJsonObject().get(key);
            else if (value.isJsonArray()) {
                int i = Integer.parseInt(key);
                value = i >= 0 && i < value.getAsJsonArray().size() ? value.getAsJsonArray().get(i) : null;
            } else return "";
        }
        if (value == null || value.isJsonNull()) return "";
        return value.isJsonPrimitive() ? value.getAsString() : value.toString();
    }
    private static void write(String filename, String text) throws IOException {
        Path path = Path.of(filename), temp = path.resolveSibling(path.getFileName()+".tmp");
        Files.createDirectories(path.getParent());

        String formatted = JSON.toJson(JsonParser.parseString(text));
        if (formatted.getBytes(StandardCharsets.UTF_8).length > 8*1024*1024) throw new IOException("Account file is too large");
        Files.writeString(temp, formatted, StandardCharsets.UTF_8);
        try { Files.move(temp, path, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING); }
        catch (AtomicMoveNotSupportedException e) { Files.move(temp, path, StandardCopyOption.REPLACE_EXISTING); }
    }
    private static String request(String[] a) throws IOException {
        URL url = URI.create(a[0]).toURL();
        if (!url.getProtocol().equals("https")) throw new IOException("HTTPS is required");
        HttpURLConnection c = (HttpURLConnection)url.openConnection(AccountProxy.authProxy());
        request = c;
        try {
            c.setConnectTimeout(10000); c.setReadTimeout(10000);
            c.setInstanceFollowRedirects(false); c.setRequestMethod(a[1]);
            c.setRequestProperty("Accept", "application/json");
            c.setRequestProperty("User-Agent", "Onyx/26.2");
            if (!a[3].isEmpty()) c.setRequestProperty("Authorization", "Bearer " + a[3]);


            if (a.length > 5 && !a[5].isEmpty()) c.setRequestProperty("X-API-Key", a[5]);
            if (!a[2].isEmpty()) {
                c.setRequestProperty("Content-Type", a[4]);
                c.setDoOutput(true);
                byte[] body = a[2].getBytes(StandardCharsets.UTF_8);
                c.setFixedLengthStreamingMode(body.length);
                try (OutputStream stream = c.getOutputStream()) { stream.write(body); }
            }
            int status = c.getResponseCode();
            JsonObject out = new JsonObject(); out.addProperty("status", status);
            InputStream stream = status >= 400 ? c.getErrorStream() : c.getInputStream();
            if (stream != null) try (stream) {
                byte[] bytes = stream.readNBytes(1024 * 1024 + 1);
                if (bytes.length > 1024 * 1024) throw new IOException("Response too large");
                try { out.add("body", JsonParser.parseString(new String(bytes, StandardCharsets.UTF_8))); }
                catch (JsonParseException ignored) {                                                  }
            }
            return out.toString();
        } finally { request = null; c.disconnect(); }
    }
    private static synchronized void listen() throws IOException {
        closeCallback();
        callback = new ServerSocket();
        try { callback.bind(new InetSocketAddress("127.0.0.1", 1337)); callback.setSoTimeout(250); }
        catch (IOException e) { closeCallback(); throw e; }
    }
    private static String poll(String expectedState) throws IOException {
        ServerSocket server;
        synchronized (AccountIo.class) { server = callback; }
        if (server == null) return "";
        try (Socket client = server.accept()) {
            client.setSoTimeout(1000);
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            InputStream input = client.getInputStream();
            int b;
            while (bytes.size() < 8192 && (b = input.read()) >= 0 && b != '\n') bytes.write(b);
            String[] line = bytes.toString(StandardCharsets.US_ASCII).trim().split(" ");
            JsonObject result = new JsonObject();
            boolean valid = false;
            if (line.length == 3 && line[0].equals("GET")) {
                try {
                    URI uri = URI.create(line[1]);
                    Map<String,String> query = new HashMap<>();
                    if (uri.getRawQuery() != null) for (String pair : uri.getRawQuery().split("&")) {
                        String[] kv = pair.split("=", 2);
                        if (kv.length == 2) query.put(URLDecoder.decode(kv[0], StandardCharsets.UTF_8),
                            URLDecoder.decode(kv[1], StandardCharsets.UTF_8));
                    }
                    valid = "/".equals(uri.getPath()) && expectedState.equals(query.get("state"));
                    if (valid) {
                        result.addProperty("code", query.getOrDefault("code", ""));
                        result.addProperty("error", query.getOrDefault("error", ""));
                    }
                } catch (IllegalArgumentException ignored) {}
            }
            byte[] body = (valid ? "Return to Minecraft to finish signing in." : "Invalid sign-in callback.")
                .getBytes(StandardCharsets.UTF_8);
            client.getOutputStream().write(((valid ? "HTTP/1.1 200 OK" : "HTTP/1.1 400 Bad Request")
                + "\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Length: "
                + body.length + "\r\n\r\n").getBytes(StandardCharsets.US_ASCII));
            client.getOutputStream().write(body);
            return valid ? result.toString() : "";
        } catch (SocketTimeoutException ignored) { return ""; }
    }
    public static synchronized void closeCallback() {
        if (callback != null) try { callback.close(); } catch (IOException ignored) {}
        callback = null;
    }
    public static void cancel() {
        AccountAvatar.cancel();
        closeCallback();
        HttpURLConnection c = request;
        if (c != null) c.disconnect();
    }
}
