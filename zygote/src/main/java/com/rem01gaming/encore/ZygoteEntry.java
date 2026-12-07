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

import android.util.Log;

import com.v7878.zygisk.ZygoteLoader;


public final class ZygoteEntry {

    private static final String TAG = "EncoreTweaks";
    private static final String SYSTEM_UI = "com.android.systemui";

    private ZygoteEntry() {
    }

    public static void premain() {
    }

    public static void main() {
        String pkg = ZygoteLoader.getPackageName();
        try {
            if (!SYSTEM_UI.equals(pkg)) {
                Log.w(TAG, "unexpected injection target: " + pkg);
            } else if (SYSTEM_UI.equals(ZygoteLoader.getProcessName())) {
                new EncoreBridge()
                        .register("RESOLVE", BinderResolver::resolve)
                        .register("TOAST", ToastNotification::show)
                        .start();
            }
        } catch (Throwable t) {
            Log.e(TAG, "failed to start in " + pkg, t);
        }
    }
}
