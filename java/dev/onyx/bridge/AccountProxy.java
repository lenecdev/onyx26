package dev.onyx.bridge;

import com.google.gson.*;
import io.netty.bootstrap.Bootstrap;
import io.netty.channel.ChannelFuture;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;


public final class AccountProxy {
    private static volatile String[] config = {"false", "false", "socks5", "", "", ""};
    private static final ExecutorService IO = Executors.newVirtualThreadPerTaskExecutor();
    private static ServerSocket http;
    private AccountProxy() {}
    public static void configure(String json) {
        JsonObject o = JsonParser.parseString(json).getAsJsonObject();
        String[] keys = {"enabled", "auth", "protocol", "address", "username", "password"};
        String[] next = new String[6];
        for (int i=0; i<keys.length; ++i) next[i] = o.has(keys[i]) ? o.get(keys[i]).getAsString() : "";
        if (!next[2].equals("socks5") && !next[2].equals("http")) throw new IllegalArgumentException("Invalid proxy protocol");
        if (Boolean.parseBoolean(next[0])) endpoint(next[3]);
        config = next;
    }

    public static boolean enabled() { return Boolean.parseBoolean(config[0]); }
    public static Proxy authProxy() throws IOException {
        String[] c = config;
        return Boolean.parseBoolean(c[0]) && Boolean.parseBoolean(c[1]) ? httpProxy() : Proxy.NO_PROXY;
    }
    public static Proxy sessionProxy() throws IOException {
        return Boolean.parseBoolean(config[0]) ? httpProxy() : Proxy.NO_PROXY;
    }
    private static synchronized Proxy httpProxy() throws IOException {
        if (http == null || http.isClosed()) {
            http = new ServerSocket(); http.bind(new InetSocketAddress("127.0.0.1", 0));
            ServerSocket server = http;
            IO.execute(() -> {
                while (!server.isClosed()) try {
                    Socket client = server.accept(); String[] c = config;
                    IO.execute(() -> serveHttp(client, c));
                } catch (IOException e) { break; }
            });
        }
        return new Proxy(Proxy.Type.HTTP, http.getLocalSocketAddress());
    }


    public static ChannelFuture connect(Bootstrap bootstrap, InetAddress address, int port) {
        String[] c = config;
        if (!Boolean.parseBoolean(c[0])) return bootstrap.connect(address, port);
        try {
            ServerSocket listener = new ServerSocket();
            listener.bind(new InetSocketAddress("127.0.0.1", 0)); listener.setSoTimeout(10000);
            InetSocketAddress local = (InetSocketAddress)listener.getLocalSocketAddress();
            IO.execute(() -> {
                try (listener; Socket client = listener.accept()) {
                    relay(client, address.getHostAddress(), port, c);
                } catch (IOException ignored) {                                                          }
            });
            return bootstrap.connect(local);
        } catch (IOException e) {

            throw new IllegalStateException("Could not open the proxy tunnel");
        }
    }
    private static void serveHttp(Socket client, String[] c) {
        try (client) {
            client.setSoTimeout(10000);
            String[] request = header(client.getInputStream()).split("\r\n", 2)[0].split(" ");
            if (request.length != 3 || !request[0].equals("CONNECT")) return;
            String[] destination = endpoint(request[1]);
            try (Socket upstream = tunnel(destination[0], Integer.parseInt(destination[1]), c)) {
                client.getOutputStream().write("HTTP/1.1 200 Connection Established\r\n\r\n".getBytes(StandardCharsets.US_ASCII));
                transferPair(client, upstream);
            }
        } catch (Exception ignored) {                                                                       }
    }
    private static void relay(Socket client, String host, int port, String[] c) throws IOException {
        try (Socket upstream = tunnel(host, port, c)) { transferPair(client, upstream); }
    }
    private static void transferPair(Socket a, Socket b) throws IOException {
        a.setSoTimeout(0); b.setSoTimeout(0);
        Future<?> upload = IO.submit(() -> copy(a, b));
        try { copy(b, a); } finally { upload.cancel(true); }
    }
    private static void copy(Socket from, Socket to) {
        try {
            from.getInputStream().transferTo(to.getOutputStream());
            to.getOutputStream().flush(); to.shutdownOutput();
        } catch (IOException ignored) {
            try { from.close(); } catch (IOException ignoredAgain) {}
            try { to.close(); } catch (IOException ignoredAgain) {}
        }
    }
    private static Socket tunnel(String host, int port, String[] c) throws IOException {


        if (!Boolean.parseBoolean(c[0])) {
            Socket direct = new Socket();
            try { direct.connect(new InetSocketAddress(host,port),10000); return direct; }
            catch (IOException e) { direct.close(); throw e; }
        }
        String[] target = endpoint(c[3]);
        Socket s = new Socket();
        try {
            s.connect(new InetSocketAddress(target[0], Integer.parseInt(target[1])), 10000);
            s.setSoTimeout(10000); s.setTcpNoDelay(true);
            InputStream in = s.getInputStream(); OutputStream out = s.getOutputStream();
            if (c[2].equals("socks5")) {
                boolean auth = !c[4].isEmpty();
                out.write(new byte[]{5,1,(byte)(auth ? 2 : 0)}); out.flush();
                if (read(in) != 5 || read(in) != (auth ? 2 : 0)) throw new IOException("SOCKS authentication rejected");
                if (auth) {
                    byte[] user = c[4].getBytes(StandardCharsets.UTF_8), pass = c[5].getBytes(StandardCharsets.UTF_8);
                    if (user.length > 255 || pass.length > 255) throw new IOException("Proxy credentials too long");
                    out.write(1); out.write(user.length); out.write(user); out.write(pass.length); out.write(pass); out.flush();
                    if (read(in) != 1 || read(in) != 0) throw new IOException("SOCKS authentication failed");
                }
                byte[] name = host.getBytes(StandardCharsets.UTF_8);
                if (name.length > 255) throw new IOException("Host too long");
                out.write(new byte[]{5,1,0,3,(byte)name.length}); out.write(name);
                out.write(port >>> 8); out.write(port & 255); out.flush();
                if (read(in) != 5 || read(in) != 0) throw new IOException("SOCKS CONNECT failed");
                read(in); int type = read(in);
                int length = switch(type) { case 1 -> 4; case 4 -> 16; case 3 -> read(in); default -> throw new IOException("Invalid SOCKS address"); };
                if (in.readNBytes(length + 2).length != length + 2) throw new EOFException();
            } else {
                String authority = (host.contains(":") ? "["+host+"]" : host) + ":" + port;
                String text = "CONNECT " + authority + " HTTP/1.1\r\nHost: " + authority + "\r\n";
                if (!c[4].isEmpty()) text += "Proxy-Authorization: Basic " + Base64.getEncoder().encodeToString(
                    (c[4]+":"+c[5]).getBytes(StandardCharsets.UTF_8)) + "\r\n";
                out.write((text+"\r\n").getBytes(StandardCharsets.US_ASCII)); out.flush();
                String[] status = header(in).split("\r\n",2)[0].split(" ");
                if (status.length < 2 || !status[1].matches("2[0-9][0-9]")) throw new IOException("HTTP CONNECT failed");
            }
            return s;
        } catch (IOException | RuntimeException e) { s.close(); throw e; }
    }
    private static int read(InputStream in) throws IOException {
        int b = in.read(); if (b < 0) throw new EOFException(); return b;
    }
    private static String header(InputStream in) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream(); int tail = 0;
        while (bytes.size() < 32768) {
            int b = read(in); bytes.write(b); tail = (tail << 8) | b;
            if (tail == 0x0d0a0d0a) return bytes.toString(StandardCharsets.US_ASCII);
        }
        throw new IOException("Proxy header too large");
    }
    private static String[] endpoint(String value) {
        int colon = value.lastIndexOf(':');
        if (colon < 1) throw new IllegalArgumentException("Use host:port for the proxy address");
        String host = value.substring(0,colon).trim();
        if (host.startsWith("[") && host.endsWith("]")) host = host.substring(1,host.length()-1);
        if (host.isBlank() || host.chars().anyMatch(Character::isWhitespace)) throw new IllegalArgumentException("Invalid proxy host");
        int port = Integer.parseInt(value.substring(colon+1));
        if (port < 1 || port > 65535) throw new IllegalArgumentException("Invalid proxy port");
        return new String[]{host, Integer.toString(port)};
    }
}
