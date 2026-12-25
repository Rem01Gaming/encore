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

import java.util.concurrent.CountDownLatch;

final class DaemonCallbackRegistrar {

    private static final String TAG = "EncoreTweaks";
    private static final long RETRY_DELAY_MS = 2000;
    private static final long MAX_RETRY_DELAY_MS = 30_000;

    private DaemonCallbackRegistrar() {
    }

    static void start() {
        OverlaySettingObserver.attachWhenReady();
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
            sleep(RETRY_DELAY_MS);
        }
    }

    private static void registerOnceThenWaitForDeath() throws RemoteException {
        IEncoreDaemon daemon = waitForDaemon();
        daemon.registerZygiskCallback(new ZygiskCallbackImpl());
        Log.i(TAG, "registered callback with encore_daemon");
        PowerSaveReporter.report();

        waitForDeath(daemon.asBinder());
    }

    private static IEncoreDaemon waitForDaemon() {
        IEncoreDaemon daemon;
        long delayMs = RETRY_DELAY_MS;
        while ((daemon = DaemonServiceClient.get()) == null) {
            sleep(delayMs);
            delayMs = Math.min(delayMs * 2, MAX_RETRY_DELAY_MS);
        }
        return daemon;
    }

    private static void waitForDeath(IBinder binder) {
        final CountDownLatch died = new CountDownLatch(1);
        try {
            binder.linkToDeath(died::countDown, 0);
            died.await();
        } catch (RemoteException e) {
            Log.w(TAG, "daemon died before linkToDeath", e);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private static void sleep(long delayMs) {
        try {
            Thread.sleep(delayMs);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }
}
