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

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.database.ContentObserver;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.provider.Settings;
import android.util.Log;

final class PowerSaveReporter {

    private static final String TAG = "EncoreTweaks";
    private static final String MIUI_SETTING_KEY = "POWER_SAVE_MODE_OPEN";

    private static volatile Context sContext;

    private PowerSaveReporter() {
    }

    static void attach(Context context) {
        try {
            context.registerReceiver(new BroadcastReceiver() {
                @Override
                public void onReceive(Context receiverContext, Intent intent) {
                    report();
                }
            }, new IntentFilter(PowerManager.ACTION_POWER_SAVE_MODE_CHANGED));
            context.getContentResolver().registerContentObserver(
                    Settings.System.getUriFor(MIUI_SETTING_KEY), false,
                    new ContentObserver(new Handler(Looper.getMainLooper())) {
                        @Override
                        public void onChange(boolean selfChange) {
                            report();
                        }
                    });
            sContext = context;
            report();
        } catch (Throwable t) {
            Log.e(TAG, "failed to attach battery saver listeners", t);
        }
    }

    static synchronized void report() {
        Context context = sContext;
        if (context == null) return;
        try {
            IEncoreDaemon daemon = DaemonServiceClient.get();
            if (daemon == null) return;
            PowerManager power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
            boolean enabled = power.isPowerSaveMode() || "1".equals(Settings.System.getString(
                    context.getContentResolver(), MIUI_SETTING_KEY));
            daemon.onPowerSaveChanged(enabled);
        } catch (Throwable t) {
            Log.w(TAG, "failed to report battery saver state", t);
        }
    }
}
