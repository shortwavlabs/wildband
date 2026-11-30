# Recorded overrides of upstream

First on the include path of everything that compiles Rings; upstream (`pichenettes/eurorack` f4cfa76, `stmlib` e3bd7c9) itself is never
edited. Both files keep their MIT notice.

| Override | Change | Why |
|---|---|---|
| `stmlib/utils/random.{h,cc}` | The generator state is bound per call to the engine that owns it, instead of one static word per process; generator and seed unchanged; a draw outside a binding is counted and is not a data race | Upstream's word is read and written by every instance on any thread: undefined behaviour, and one instance's noise depended on the others (docs/p1/RINGS-PRODUCTION-PLAN.md §4) |

The per-thread part is only the pointer. Two engines on one thread, or one engine moving between threads, keep their own streams
(`tests/RingsTests.cpp`, RP-06). A pthread key is used rather than C++ `thread_local`; whether `thread_local` would allocate on first use
here was not shown and is not claimed.

```diff
--- a/stmlib/utils/random.h
+++ b/stmlib/utils/random.h
@@ -25,27 +25,51 @@
 // -----------------------------------------------------------------------------
 //
 // Fast 16-bit pseudo random number generator.
+//
+// MODIFIED for WILDBAND (2026): the state is not one word per process. Each engine owns its word and binds it, for the
+// calling thread, around each call into Rings (Random::Binding). Generator and seed are upstream's. See ../../README.md.
 
 #ifndef STMLIB_UTILS_RANDOM_H_
 #define STMLIB_UTILS_RANDOM_H_
 
+#include <pthread.h>
+
+#include <atomic>
+
 #include "stmlib/stmlib.h"
 
 namespace stmlib {
 
 class Random {
  public:
-  static inline uint32_t state() { return rng_state_; }
+  static const uint32_t kSeed = 0x21;  // upstream's initial state
 
-  static inline void Seed(uint32_t seed) {
-    rng_state_ = seed;
-  }
+  // While it lives, code on this thread draws from `state`. Bindings nest.
+  class Binding {
+   public:
+    explicit Binding(uint32_t* state) : previous_(pthread_getspecific(key_)) { pthread_setspecific(key_, state); }
+    ~Binding() { pthread_setspecific(key_, previous_); }
+   private:
+    void* previous_;
+    DISALLOW_COPY_AND_ASSIGN(Binding);
+  };
 
+  static inline uint32_t state() { uint32_t* s = bound(); return s ? *s : unbound_.load(std::memory_order_relaxed); }
+  static inline void Seed(uint32_t seed) { uint32_t* s = bound(); if (s) *s = seed; else unbound_.store(seed, std::memory_order_relaxed); }
+
   static inline uint32_t GetWord() {
-    rng_state_ = rng_state_ * 1664525L + 1013904223L;
-    return state();
+    uint32_t* s = bound();
+    if (s) {
+      *s = *s * 1664525L + 1013904223L;
+      return *s;
+    }
+    // Not bound: never in WILDBAND (counted, and checked to be zero), and never a data race.
+    unbound_calls_.fetch_add(1, std::memory_order_relaxed);
+    uint32_t next = unbound_.load(std::memory_order_relaxed) * 1664525L + 1013904223L;
+    unbound_.store(next, std::memory_order_relaxed);
+    return next;
   }
-  
+
   static inline int16_t GetSample() {
     return static_cast<int16_t>(GetWord() >> 16);
   }
@@ -54,9 +78,15 @@
     return static_cast<float>(GetWord()) / 4294967296.0f;
   }
 
+  static uint64_t unbound_calls() { return unbound_calls_.load(std::memory_order_relaxed); }
+
  private:
-  static uint32_t rng_state_;
+  static inline uint32_t* bound() { return static_cast<uint32_t*>(pthread_getspecific(key_)); }
 
+  static pthread_key_t key_;  // created when the binary is loaded, before any audio thread runs
+  static std::atomic<uint32_t> unbound_;
+  static std::atomic<uint64_t> unbound_calls_;
+
   DISALLOW_COPY_AND_ASSIGN(Random);
 };
 
--- a/stmlib/utils/random.cc
+++ b/stmlib/utils/random.cc
@@ -25,12 +25,22 @@
 // -----------------------------------------------------------------------------
 //
 // Random number generator.
+//
+// MODIFIED for WILDBAND (2026): see random.h.
 
 #include "stmlib/utils/random.h"
 
 namespace stmlib {
 
+static pthread_key_t CreateKey() {
+  pthread_key_t key;
+  pthread_key_create(&key, 0);
+  return key;
+}
+
 /* static */
-uint32_t Random::rng_state_ = 0x21;
+pthread_key_t Random::key_ = CreateKey();
+std::atomic<uint32_t> Random::unbound_(Random::kSeed);
+std::atomic<uint64_t> Random::unbound_calls_(0);
 
 }  // namespace stmlib
```
