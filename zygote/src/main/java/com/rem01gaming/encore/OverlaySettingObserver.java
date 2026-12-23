/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.rem01gaming.encore;

import android.content.Context;
import android.database.ContentObserver;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.util.Log;

final class OverlaySettingObserver {

    private static final String TAG = "EncoreTweaks";
    private static final String SETTING_KEY = "encore_overlay_enabled";

    private static OverlayController sOverlay;
    private static ContentObserver sObserver;
    private static Handler sMainHandler;

    private static synchronized Handler mainHandler() {
        if (sMainHandler == null) sMainHandler = new Handler(Looper.getMainLooper());
        return sMainHandler;
    }

    private OverlaySettingObserver() {
    }

    private static boolean sWaiting;

    static synchronized void attachWhenReady() {
        if (sObserver != null || sWaiting) return;
        sWaiting = true;
        Thread t = new Thread(() -> {
            try {
                for (int i = 0; i < 600; i++) {
                    Context ctx = ToastNotification.getApplicationContextOrNull();
                    if (ctx != null && Looper.getMainLooper() != null) {
                        attach(ctx);
                        PowerSaveReporter.attach(ctx);
                        return;
                    }
                    Thread.sleep(500);
                }
                Log.e(TAG, "gave up waiting for SystemUI application context");
            } catch (InterruptedException ignored) {
            } finally {
                sWaiting = false;
            }
        }, "encore-overlay-attach");
        t.setDaemon(true);
        t.start();
    }

    static void attach(Context context) {
        if (sObserver != null) return;
        try {
            sObserver = new ContentObserver(mainHandler()) {
                @Override
                public void onChange(boolean selfChange) {
                    apply(context);
                }
            };
            context.getContentResolver().registerContentObserver(
                    Settings.System.getUriFor(SETTING_KEY), false, sObserver);
            mainHandler().post(() -> apply(context));
            Log.i(TAG, "overlay setting observer attached");
        } catch (Throwable t) {
            Log.e(TAG, "failed to attach overlay setting observer", t);
        }
    }

    private static void apply(Context context) {
        if (Looper.myLooper() != Looper.getMainLooper()) {
            mainHandler().post(() -> apply(context));
            return;
        }
        boolean enabled;
        try {
            String raw = Settings.System.getString(
                    context.getContentResolver(), SETTING_KEY);
            enabled = "true".equals(raw) || "1".equals(raw);
            Log.i(TAG, SETTING_KEY + "=" + raw + " -> enabled=" + enabled);
        } catch (Throwable t) {
            Log.e(TAG, "failed to read overlay setting", t);
            return;
        }

        if (enabled) {
            if (sOverlay == null) {
                sOverlay = new OverlayController();
                try {
                    sOverlay.start(context);
                } catch (Throwable t) {
                    Log.e(TAG, "failed to start overlay", t);
                    sOverlay = null;
                }
            }
        } else if (sOverlay != null) {
            sOverlay.stop();
            sOverlay = null;
        }
    }
}
