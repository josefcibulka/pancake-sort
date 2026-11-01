#pragma once

#include <cassert>
#include <cctype>
#include <cinttypes>
#include <iostream>

#include <array>
#include <bit>
#include <functional>
#include <optional>
#include <queue>

#include "MixedStack.h"
#include "Stack.h"
#include "constants.h"

template<typename StackType>
class HeapElement {
public:
  enum FlipsProcessed {
    FLIPS_NONE = 0,
    FLIPS_JOINS = 1, // joins were tried and the resulting stacks are in heap
    FLIPS_NON_NEGATIVE = 2, // flips not decreasing number of adjacencies tried
  };

  HeapElement(
      StackType s_, uint8_t dep_, uint8_t lb_, uint8_t racnt_,
      HeapElement::FlipsProcessed flips_processed_ = HeapElement::FLIPS_NONE,
      bool known_wastie_ = false, std::optional<MixedStack> ms_ = std::nullopt)
      : s(s_), dep(dep_), lb(lb_), racnt(racnt_),
        flips_processed(flips_processed_), known_wastie(known_wastie_),
        ms(ms_) {}

  StackType s;
  uint8_t dep;   // depth ... distance (number of flips) from the initial stack
  uint8_t lb;    // lower bound on the initial stack (i.e., dep is counted, too)
  uint8_t racnt; // remaining adjacencies
  // Types of flips that were tried and the resulting stacks were added to the
  // heap. The lower bound lb already takes this into account, so when
  // flips_processed are joins, the lb is the number of adjacencies remaining to
  // be done plus one.
  FlipsProcessed flips_processed;
  bool known_wastie;
  std::optional<MixedStack> ms;
};

// A 2-level queue used in the A* search.
// First level: buckets per lower bound, the lower ones are taken first
// Second, leaf level: buckets per depth, the higher ones are taken first
//                   - the reason is that they are closer to the target
template<typename StackType>
class BucketedQueue {
public:
  static uint64_t maxheapsize; // stats - max size that the heap ever reached
  static uint64_t heap_adds;   // stats - number of calls to add

  BucketedQueue() {}
  ~BucketedQueue() {}

  // Pops the next element (smallest lower bound, highest depth) and returns it.
  HeapElement<StackType> top_pop();

  void add(HeapElement<StackType> el);

  // Resets the bucketed queue. This is preferred over recreating it, because
  // when resizing, the compiler keeps the allocation of the vector as is, so
  // we don't lose time on re-allocations when the vector grows again.
  void reset();

  bool empty() { return _size == 0; }

  // Whether a fist-level bucket is empty.
  bool empty_lb(std::size_t lb) { return _size_lb[lb] == 0; }

  size_t size() { return _size; }

private:
  // Each vector is one leaf bucket
  std::vector<HeapElement<StackType>> _qs[MAX_STEP][MAX_STEP];
  // The sum of the number of element in the buckets.
  std::size_t _size = 0;
  // The smallest lower bound with a non-empty bucket.
  int _first_lb = MAX_STEP;
  // Size of the first-level buckets.
  std::size_t _size_lb[MAX_STEP]{};
  // For each lower bound lb, a bitmap specifying for which depths dep,
  // _qs[lb][dep] is non-empty. The leftmost 1-entry then determines from which
  // _qs to take the next stack for processing.
  unsigned _dep_bitmap[MAX_STEP];
};


template<typename StackType>
uint64_t BucketedQueue<StackType>::maxheapsize = 0;
template<typename StackType>
uint64_t BucketedQueue<StackType>::heap_adds = 0;

template<typename StackType>
void BucketedQueue<StackType>::reset() {
  _size = 0;
  _first_lb = MAX_STEP;
  for (size_t i = 0; i < MAX_STEP; ++i) {
    _size_lb[i] = 0;
    _dep_bitmap[i] = 0;
    for (size_t j = 0; j < MAX_STEP; ++j) {
      _qs[i][j].clear();
    }
  }
}

template<typename StackType>
HeapElement<StackType> BucketedQueue<StackType>::top_pop() {
  assert(!empty());
  int fl = _first_lb;
  // This first-level bucket becomes empty after the pop.
  if (_size_lb[_first_lb] == 1) {
    for (std::size_t i = fl + 1; i < MAX_STEP; ++i) {
      if (!empty_lb(i)) {
        _first_lb = i;
        break;
      }
    }
    if (_first_lb == fl) {
      _first_lb = MAX_STEP;
    }
  }

  int ld = 31 - std::countl_zero(_dep_bitmap[fl]);  
  // This leaf bucket becomes empty after the pop.
  if (_qs[fl][ld].size() == 1) {
    _dep_bitmap[fl] -= (1 << ld);
  }

  HeapElement el = _qs[fl][ld].back();
  _qs[fl][ld].pop_back();
  _size--;
  _size_lb[fl]--;
  return el;
}

template<typename StackType>
void BucketedQueue<StackType>::add(HeapElement<StackType> el) {
#ifdef DEBUG_PRINT
  std::cout << "Adding to heap: " << el.s << "racnt: " << int(el.racnt)
            << " lb: " << int(el.lb) << " dep : " << int(el.dep) << std::endl;
#endif
  heap_adds++;
  if (_qs[el.lb][el.dep].empty()) {
    if (el.lb < _first_lb) {
      _first_lb = el.lb;
    }
    _dep_bitmap[el.lb] += (1 << el.dep);
  }
  _qs[el.lb][el.dep].push_back(el);
  _size++;
  maxheapsize = std::max(_size, maxheapsize);
  _size_lb[el.lb]++;
}
