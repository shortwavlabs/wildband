// Copyright 2012 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Fast 16-bit pseudo random number generator.
//
// MODIFIED for WILDBAND (2026): the state is not one word per process. Each engine owns its word and binds it, for the
// calling thread, around each call into Rings (Random::Binding). Generator and seed are upstream's. See ../../README.md.

#ifndef STMLIB_UTILS_RANDOM_H_
#define STMLIB_UTILS_RANDOM_H_

#include <pthread.h>

#include <atomic>

#include "stmlib/stmlib.h"

namespace stmlib {

class Random {
 public:
  static const uint32_t kSeed = 0x21;  // upstream's initial state

  // While it lives, code on this thread draws from `state`. Bindings nest.
  class Binding {
   public:
    explicit Binding(uint32_t* state) : previous_(pthread_getspecific(key_)) { pthread_setspecific(key_, state); }
    ~Binding() { pthread_setspecific(key_, previous_); }
   private:
    void* previous_;
    DISALLOW_COPY_AND_ASSIGN(Binding);
  };

  static inline uint32_t state() { uint32_t* s = bound(); return s ? *s : unbound_.load(std::memory_order_relaxed); }
  static inline void Seed(uint32_t seed) { uint32_t* s = bound(); if (s) *s = seed; else unbound_.store(seed, std::memory_order_relaxed); }

  static inline uint32_t GetWord() {
    uint32_t* s = bound();
    if (s) {
      *s = *s * 1664525L + 1013904223L;
      return *s;
    }
    // Not bound: never in WILDBAND (counted, and checked to be zero), and never a data race.
    unbound_calls_.fetch_add(1, std::memory_order_relaxed);
    uint32_t next = unbound_.load(std::memory_order_relaxed) * 1664525L + 1013904223L;
    unbound_.store(next, std::memory_order_relaxed);
    return next;
  }

  static inline int16_t GetSample() {
    return static_cast<int16_t>(GetWord() >> 16);
  }

  static inline float GetFloat() {
    return static_cast<float>(GetWord()) / 4294967296.0f;
  }

  static uint64_t unbound_calls() { return unbound_calls_.load(std::memory_order_relaxed); }

 private:
  static inline uint32_t* bound() { return static_cast<uint32_t*>(pthread_getspecific(key_)); }

  static pthread_key_t key_;  // created when the binary is loaded, before any audio thread runs
  static std::atomic<uint32_t> unbound_;
  static std::atomic<uint64_t> unbound_calls_;

  DISALLOW_COPY_AND_ASSIGN(Random);
};

}  // namespace stmlib

#endif  // STMLIB_UTILS_RANDOM_H_
