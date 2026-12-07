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

import java.lang.reflect.Field;
import java.lang.reflect.Modifier;

/** RESOLVE command: reads a static int constant, e.g. a binder TRANSACTION_* code. */
public final class BinderResolver {

    private BinderResolver() {
    }

    /**
     * @param query {@code package.Class[.Stub]::FIELD}, e.g.
     *              {@code android.os.IPowerManager.Stub::TRANSACTION_isInteractive}
     * @return the field value as a decimal string
     */
    public static String resolve(String query) throws Exception {
        int separator = query.indexOf("::");
        if (separator <= 0 || separator + 2 >= query.length()) {
            throw new IllegalArgumentException("malformed query, expected Class::FIELD");
        }

        String className = query.substring(0, separator);
        String fieldName = query.substring(separator + 2);

        // Source notation (Outer.Stub) to binary name (Outer$Stub).
        int stub = className.indexOf(".Stub");
        if (stub >= 0) {
            className = className.substring(0, stub) + "$Stub" + className.substring(stub + 5);
        }

        try {
            Class<?> target = Class.forName(className, false, BinderResolver.class.getClassLoader());
            Field field = target.getDeclaredField(fieldName);
            if (field.getType() != int.class || !Modifier.isStatic(field.getModifiers())) {
                throw new IllegalArgumentException("field is not a static int: " + fieldName);
            }
            field.setAccessible(true);
            return Integer.toString(field.getInt(null));
        } catch (ReflectiveOperationException | LinkageError e) {
            throw new Exception(e.getClass().getSimpleName() + ": " + e.getMessage(), e);
        }
    }
}
