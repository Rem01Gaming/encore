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
import android.graphics.PixelFormat;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.util.Log;

final class OverlayController {

    private static final String TAG = "EncoreTweaks";
    private static final long POLL_INTERVAL_MS = 500;

    private final Handler mMainHandler = new Handler(Looper.getMainLooper());
    private OverlayView mView;
    private Thread mPollThread;
    private volatile boolean mRunning;

    void start(Context context) {
        if (mRunning) return;
        mRunning = true;

        mView = new OverlayView(context);
        WindowManager.LayoutParams params = new WindowManager.LayoutParams(
                WindowManager.LayoutParams.WRAP_CONTENT,
                WindowManager.LayoutParams.WRAP_CONTENT,
                2015,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE,
                PixelFormat.TRANSLUCENT);
        params.gravity = Gravity.RIGHT | Gravity.TOP;
        params.setTitle("Encore Overlay");

        WindowManager wm = (WindowManager) context.getSystemService(Context.WINDOW_SERVICE);
        try {
            wm.addView(mView, params);
        } catch (Throwable t) {
            mRunning = false;
            mView = null;
            Log.e(TAG, "addView failed", t);
            throw t;
        }

        mPollThread = new Thread(() -> {
            while (mRunning) {
                final String data = pollDaemon();
                if (data != null) {
                    mMainHandler.post(() -> {
                        if (mView != null) mView.updateData(data);
                    });
                }
                try {
                    Thread.sleep(POLL_INTERVAL_MS);
                } catch (InterruptedException e) {
                    return;
                }
            }
        }, "encore-overlay-poller");
        mPollThread.start();
        Log.i(TAG, "overlay started");
    }

    void stop() {
        if (!mRunning) return;
        mRunning = false;
        if (mPollThread != null) {
            mPollThread.interrupt();
            mPollThread = null;
        }
        if (mView != null) {
            try {
                WindowManager wm = (WindowManager) mView.getContext()
                        .getSystemService(Context.WINDOW_SERVICE);
                wm.removeView(mView);
            } catch (Throwable t) {
                Log.w(TAG, "failed to remove overlay view", t);
            }
            mView = null;
        }
        Log.i(TAG, "overlay stopped");
    }

    private static String pollDaemon() {
        try {
            IEncoreDaemon daemon = DaemonServiceClient.get();
            return daemon != null ? daemon.getOverlayData() : null;
        } catch (Throwable t) {
            return null;
        }
    }
}
