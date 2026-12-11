/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.rem01gaming.encore;

import android.net.LocalServerSocket;
import android.net.LocalSocket;
import android.os.Process;
import android.util.Log;

import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Reader;
import java.io.Writer;
import java.io.BufferedReader;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;

public final class EncoreBridge {

    private static final String TAG = "EncoreTweaks";
    private static final String SOCKET_NAME = "encore_bridge";
    private static final long INITIAL_RETRY_DELAY_MS = 100;
    private static final long MAX_RETRY_DELAY_MS = 2000;

    public interface Command {
        String run(String args) throws Exception;
    }

    private final Map<String, Command> commands = new HashMap<>();
    private boolean started;

    public synchronized EncoreBridge register(String name, Command command) {
        if (started) throw new IllegalStateException("register() after start()");
        commands.put(name, command);
        return this;
    }

    public synchronized void start() {
        if (started) return;
        started = true;

        Thread listener = new Thread(this::listen, "EncoreBridge-Listener");
        listener.setDaemon(true);
        listener.start();
    }

    private void listen() {
        // Android can briefly run two com.android.systemui processes at boot (one is
        // dropped by ActivityManager shortly after), and Zygisk injects both. The stale
        // one may win the bind race, so keep retrying until the name is free.
        long delayMs = INITIAL_RETRY_DELAY_MS;
        while (true) {
            try (LocalServerSocket server = new LocalServerSocket(SOCKET_NAME)) {
                Log.i(TAG, "bridge listening with " + commands.size() + " commands");
                delayMs = INITIAL_RETRY_DELAY_MS;
                while (true) {
                    LocalSocket client = server.accept();
                    if (!isTrustedPeer(client)) {
                        Log.w(TAG, "rejected connection from untrusted uid");
                        closeQuietly(client);
                        continue;
                    }

                    Thread worker = new Thread(() -> serve(client), "EncoreBridge-Client");
                    worker.setDaemon(true);
                    worker.start();
                }
            } catch (IOException e) {
                Log.w(TAG, "bridge listener failed, retrying in " + delayMs + "ms", e);
            }

            try {
                Thread.sleep(delayMs);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                return;
            }
            delayMs = Math.min(delayMs * 2, MAX_RETRY_DELAY_MS);
        }
    }

    private static boolean isTrustedPeer(LocalSocket client) {
        try {
            int uid = client.getPeerCredentials().getUid();
            return uid == Process.ROOT_UID || uid == Process.SHELL_UID;
        } catch (IOException e) {
            return false;
        }
    }

    private void serve(LocalSocket client) {
        try (LocalSocket socket = client) {
            serve(new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8),
                    new OutputStreamWriter(socket.getOutputStream(), StandardCharsets.UTF_8));
        } catch (IOException e) {
            Log.w(TAG, "client I/O error", e);
        }
    }

    void serve(Reader reader, Writer writer) throws IOException {
        BufferedReader in = new BufferedReader(reader);
        String line;
        while ((line = in.readLine()) != null) {
            if (line.isEmpty()) continue;
            writer.write(dispatch(line));
            writer.write('\n');
            writer.flush();
        }
    }

    String dispatch(String line) {
        int space = line.indexOf(' ');
        String name = space < 0 ? line : line.substring(0, space);
        String args = space < 0 ? "" : line.substring(space + 1);

        Command command = commands.get(name);
        if (command == null) return "ERR unknown command: " + name;

        try {
            String payload = command.run(args);
            return payload == null || payload.isEmpty() ? "OK" : oneLine("OK " + payload);
        } catch (Throwable t) {
            Log.w(TAG, name + " failed", t);
            return oneLine("ERR " + t.getMessage());
        }
    }

    private static String oneLine(String reply) {
        return reply.replace('\n', ' ').replace('\r', ' ');
    }

    private static void closeQuietly(LocalSocket socket) {
        try {
            socket.close();
        } catch (IOException ignored) {
        }
    }
}
