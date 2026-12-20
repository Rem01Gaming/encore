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
import android.os.Handler;
import android.os.Looper;
import android.widget.Toast;

import java.lang.reflect.Method;

public final class ToastNotification {

    private static Handler mainHandler;

    private ToastNotification() {
    }

    public static void show(int duration, String message) {
        if (message == null || message.isEmpty()) {
            throw new IllegalArgumentException("empty message");
        }

        Context context = currentContext();
        Handler handler = getMainHandler();
        if (context == null || handler == null) {
            throw new IllegalStateException("SystemUI is not ready yet");
        }

        handler.post(() -> Toast.makeText(context, message, duration).show());
    }

    private static Context currentContext() {
        try {
            Class<?> activityThread = Class.forName("android.app.ActivityThread");
            Method currentApplication = activityThread.getDeclaredMethod("currentApplication");
            Context context = (Context) currentApplication.invoke(null);
            if (context != null) return context;
            Method getSystemContext = activityThread.getDeclaredMethod("getSystemContext");
            return (Context) getSystemContext.invoke(activityThread.getMethod("currentActivityThread").invoke(null));
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException("cannot resolve application context", e);
        }
    }

    static Context getContext() {
        return currentContext();
    }

    static Context getApplicationContextOrNull() {
        try {
            Class<?> activityThread = Class.forName("android.app.ActivityThread");
            Method currentApplication = activityThread.getDeclaredMethod("currentApplication");
            return (Context) currentApplication.invoke(null);
        } catch (Throwable t) {
            return null;
        }
    }

    private static synchronized Handler getMainHandler() {
        if (mainHandler == null) {
            Looper mainLooper = Looper.getMainLooper();
            if (mainLooper == null) return null;
            mainHandler = new Handler(mainLooper);
        }
        return mainHandler;
    }
}
