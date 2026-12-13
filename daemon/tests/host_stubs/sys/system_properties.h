// Host-only stub so the daemon can be compiled and tested off-device.
#ifndef STUB_SYS_SYSTEM_PROPERTIES_H_
#define STUB_SYS_SYSTEM_PROPERTIES_H_
#define PROP_VALUE_MAX 92
static inline int __system_property_get(const char*, char* v) {
  v[0] = 0;
  return 0;
}
#endif
