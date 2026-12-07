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

    public static String show(String args) throws Exception {
        int duration = Toast.LENGTH_SHORT;
        String message = args;

        int space = args.indexOf(' ');
        if (space > 0) {
            String token = args.substring(0, space);
            if (token.equals("SHORT") || token.equals("LONG")) {
                duration = token.equals("LONG") ? Toast.LENGTH_LONG : Toast.LENGTH_SHORT;
                message = args.substring(space + 1);
            }
        }
        if (message.isEmpty()) throw new IllegalArgumentException("empty message");

        Context context = currentContext();
        Handler handler = getMainHandler();
        if (context == null || handler == null) throw new IllegalStateException("SystemUI is not ready yet");

        final int finalDuration = duration;
        final String finalMessage = message;
        handler.post(() -> Toast.makeText(context, finalMessage, finalDuration).show());
        return null;
    }

    private static Context currentContext() {
        try {
            Class<?> activityThread = Class.forName("android.app.ActivityThread");
            Method currentApplication = activityThread.getDeclaredMethod("currentApplication");
            return (Context) currentApplication.invoke(null);
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException("cannot resolve application context", e);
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
