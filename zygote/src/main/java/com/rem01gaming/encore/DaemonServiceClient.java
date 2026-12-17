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
import android.util.Log;

import java.lang.reflect.Method;

public final class DaemonServiceClient {

    private static final String TAG = "EncoreTweaks";
    private static final String SERVICE_NAME = "encore_daemon";

    private static volatile IEncoreDaemon cached;

    private DaemonServiceClient() {
    }

    public static IEncoreDaemon get() {
        IEncoreDaemon existing = cached;
        if (existing != null && existing.asBinder().isBinderAlive()) {
            return existing;
        }

        IBinder binder = getServiceBinder();
        if (binder == null) return null;

        IEncoreDaemon proxy = IEncoreDaemon.Stub.asInterface(binder);
        cached = proxy;
        return proxy;
    }

    private static IBinder getServiceBinder() {
        try {
            Class<?> serviceManager = Class.forName("android.os.ServiceManager");
            Method getService = serviceManager.getDeclaredMethod("getService", String.class);
            getService.setAccessible(true);
            return (IBinder) getService.invoke(null, SERVICE_NAME);
        } catch (ReflectiveOperationException e) {
            Log.e(TAG, "failed to resolve ServiceManager.getService", e);
            return null;
        }
    }
}
