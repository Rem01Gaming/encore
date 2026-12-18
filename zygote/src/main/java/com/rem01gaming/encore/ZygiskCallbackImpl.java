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

import android.os.Binder;

final class ZygiskCallbackImpl extends IEncoreZygiskCallback.Stub {

    private static final int ROOT_UID = 0;

    private static void enforceCallerIsDaemon() {
        int uid = Binder.getCallingUid();
        if (uid != ROOT_UID) {
            throw new SecurityException("caller uid " + uid + " is not allowed");
        }
    }

    @Override
    public String resolveBinderTxCode(String query) {
        enforceCallerIsDaemon();
        try {
            return BinderResolver.resolve(query);
        } catch (IllegalArgumentException e) {
            throw e;
        } catch (Exception e) {
            throw new IllegalStateException(e.getMessage(), e);
        }
    }

    @Override
    public void showToast(int duration, String message) {
        enforceCallerIsDaemon();
        try {
            ToastNotification.show(duration, message);
        } catch (IllegalArgumentException | IllegalStateException e) {
            throw e;
        } catch (Exception e) {
            throw new IllegalStateException(e.getMessage(), e);
        }
    }
}
