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

struct ANativeWindow;
struct ANativeWindowBuffer;

namespace android {

class Surface {
 public:
#ifdef NO_WINDOW_HOOKS
  int dequeueBuffer(ANativeWindowBuffer** buffer, int* fence);
  int queueBuffer(ANativeWindowBuffer* buffer, int fence);
#else
  static int hook_dequeueBuffer(ANativeWindow* window,
                                ANativeWindowBuffer** buffer, int* fence);
  static int hook_queueBuffer(ANativeWindow* window,
                              ANativeWindowBuffer* buffer, int fence);
  static int hook_cancelBuffer(ANativeWindow* window,
                               ANativeWindowBuffer* buffer, int fence);
#endif
};

#ifdef NO_WINDOW_HOOKS
int Surface::dequeueBuffer(ANativeWindowBuffer**, int*) { return 0; }
int Surface::queueBuffer(ANativeWindowBuffer*, int) { return 1; }
#else
int Surface::hook_dequeueBuffer(ANativeWindow*, ANativeWindowBuffer**, int*) {
  return 0;
}
int Surface::hook_queueBuffer(ANativeWindow*, ANativeWindowBuffer*, int) {
  return 1;
}
int Surface::hook_cancelBuffer(ANativeWindow*, ANativeWindowBuffer*, int) {
  return 2;
}
#endif

}  // namespace android
