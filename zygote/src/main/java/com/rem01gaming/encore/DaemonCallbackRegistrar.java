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

import android.os.IBinder;
import android.os.RemoteException;
import android.util.Log;

final class DaemonCallbackRegistrar {

    private static final String TAG = "EncoreTweaks";
    private static final long RETRY_DELAY_MS = 2000;

    private DaemonCallbackRegistrar() {
    }

    static void start() {
        Thread thread = new Thread(DaemonCallbackRegistrar::runForever,
                "encore-daemon-registrar");
        thread.setDaemon(true);
        thread.start();
    }

    private static void runForever() {
        while (true) {
            try {
                registerOnceThenWaitForDeath();
            } catch (Throwable t) {
                Log.e(TAG, "daemon callback registration loop failed, retrying", t);
            }
            sleep();
        }
    }

    private static void registerOnceThenWaitForDeath() throws RemoteException {
        IEncoreDaemon daemon = waitForDaemon();
        daemon.registerZygiskCallback(new ZygiskCallbackImpl());
        Log.i(TAG, "registered callback with encore_daemon");
        waitForDeath(daemon.asBinder());
    }

    private static IEncoreDaemon waitForDaemon() {
        IEncoreDaemon daemon;
        while ((daemon = DaemonServiceClient.get()) == null) {
            sleep();
        }
        return daemon;
    }

    private static void waitForDeath(IBinder binder) {
        final Object lock = new Object();
        IBinder.DeathRecipient recipient = () -> {
            synchronized (lock) {
                lock.notifyAll();
            }
        };
        try {
            binder.linkToDeath(recipient, 0);
        } catch (RemoteException e) {
            // Already dead, fall through so the caller retries immediately.
            return;
        }
        synchronized (lock) {
            while (binder.isBinderAlive()) {
                try {
                    lock.wait(5000);
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    return;
                }
            }
        }
    }

    private static void sleep() {
        try {
            Thread.sleep(RETRY_DELAY_MS);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }
}
