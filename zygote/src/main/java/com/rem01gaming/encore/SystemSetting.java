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

import android.content.Context;
import android.provider.Settings;

public final class SystemSetting {

    private static final String TABLE_SYSTEM = "system";
    private static final String TABLE_GLOBAL = "global";
    private static final String TABLE_SECURE = "secure";

    private SystemSetting() {
    }

    public static String get(String table, String key) {
        Context context = requireContext();
        switch (table) {
            case TABLE_SYSTEM:
                return Settings.System.getString(context.getContentResolver(), key);
            case TABLE_GLOBAL:
                return Settings.Global.getString(context.getContentResolver(), key);
            case TABLE_SECURE:
                return Settings.Secure.getString(context.getContentResolver(), key);
            default:
                throw new IllegalArgumentException("unknown settings table: " + table);
        }
    }

    public static void put(String table, String key, String value) {
        Context context = requireContext();
        boolean ok;
        switch (table) {
            case TABLE_SYSTEM:
                ok = Settings.System.putString(context.getContentResolver(), key, value);
                break;
            case TABLE_GLOBAL:
                ok = Settings.Global.putString(context.getContentResolver(), key, value);
                break;
            case TABLE_SECURE:
                ok = Settings.Secure.putString(context.getContentResolver(), key, value);
                break;
            default:
                throw new IllegalArgumentException("unknown settings table: " + table);
        }
        if (!ok) {
            throw new IllegalStateException("failed to put " + table + "/" + key);
        }
    }

    private static Context requireContext() {
        Context context = ToastNotification.getContext();
        if (context == null) {
            throw new IllegalStateException("SystemUI is not ready yet");
        }
        return context;
    }
}
