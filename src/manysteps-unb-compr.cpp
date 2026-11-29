/*
    Pancake sorting program (see kam.mff.cuni.cz/~cibulka/pancakes)
    Copyright (C) 2009-2026  Josef Cibulka
*/

/* See e.g. wikipedia for the definition of pancake sorting.
 * See http://arxiv.org/abs/0901.3119 for more details on the algorithm
 * including references to the sources of its main ideas.
 *
 * Finds all unburnt stacks of a given size finaln with required number of flips
 * from a given interval {minwr, ..., maxwr}.
 * Starts by generating the stacks of size START. From each of them, generates
 * stacks of size finaln in steps. In each step, a stack is enlarged by one by
 * first adding a new largest pancake to the bottom (this stack needs exactly
 * the same number of flips as the original one) and then doing two flips, first
 * of which flips the whole stack. This way all the stacks of size finaln would
 * be generated. The intermediate stacks that would produce stacks of size
 * finaln sortable in < minwr flips are pruned. A*search is used to determine
 * the needed number of flips for a given stack.
 *
 * User can also choose to generate only 1/frac of stacks of size START.
 * Run the program without paramaters to find out how.
 */

#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

// #define DEBUG_PRINT

#include "BucketedQueue.h"
#include "FileFormats.h"
#include "GreedoTools.h"
#include "Stack.h"
#include "StackLog.h"
#include "constants.h"

using std::vector;

#define START 10
#define STARTUB 13      // hint for asearch
#define GREEDO_START 12 // from what size to start checking greedos

int minwr, maxwr;
int finaln; // size of the final stacks (first param. of the program)
int frac;   // try only 1/frac of stacks of size START
int modeq;  // try the modeq-th of frac parts of the stacks
StackLog slog;
std::vector<GreedoSet> greedos;

// Priority queue to store the stacks for A* search
BucketedQueue<MixedStack> heap;

// Array indexed by the values of the FlipsProcessed enum, for which it stores
// the next element.
constexpr HeapElement<MixedStack>::FlipsProcessed next_fp_list[3]{
    HeapElement<MixedStack>::FLIPS_JOINS,
    HeapElement<MixedStack>::FLIPS_NON_NEGATIVE,
    HeapElement<MixedStack>::FLIPS_NON_NEGATIVE};
// Diff in adjacencies to look for when processing a heap element with the given
// value of FlipsProcessed. E.g. at FLIPS_NONE, we will process flips adding 1
// adjacency, before we move to FLIPS_JOINS.
constexpr int adj_diff_want_list[3]{1, 0, -1};

uint64_t gr_check_cnt[MAX_SIZE];
uint64_t joins = 0;
uint64_t neutral_wastes = 0;
uint64_t break_joins = 0;
uint64_t breaks = 0;
uint64_t greedos_found = 0;

void check_greedo_and_add_to_heap(int *ub, const MixedStack &s, int dep,
                                  uint8_t lb, int racnt) {
  if (racnt <= GREEDO_START) {
    gr_check_cnt[racnt]++;
    if (!greedos[racnt].check_stack(s)) {
      // Put the stack back to heap, as a known wastie, so also lb
      // increased.
      uint8_t nlow = lb + 1;
      if (nlow < *ub) {
        heap.add(HeapElement<MixedStack>(
            s, dep, nlow, racnt, HeapElement<MixedStack>::FLIPS_NONE, true));
      }
      return;
    } else {
      greedos_found++;
      *ub = lb;
    }
  }

  heap.add(HeapElement<MixedStack>(s, dep, lb, racnt,
                                   HeapElement<MixedStack>::FLIPS_NONE, false));
}

//    A*SEARCH
// ub is the length of the shortest sorting sequence known so far
int asearch(int ub) {
  while (!heap.empty()) {
    HeapElement<MixedStack> el = heap.top_pop();
    if (el.lb >= ub) {
      return ub;
    }
    MixedStack s = el.s;
#ifdef DEBUG_PRINT
    std::cout << "Taking from heap: " << s << "racnt: " << (int)el.racnt
              << " lb: " << (int)el.lb << std::endl;
#endif
    if (el.racnt == 0) {
      assert(el.dep < ub);
      return el.dep;
    }

    if (el.racnt <= GREEDO_START && !el.known_wastie &&
        el.flips_processed == HeapElement<MixedStack>::FLIPS_NONE) {
      gr_check_cnt[el.racnt]++;
      if (greedos[el.racnt].check_stack(s)) {
        greedos_found++;
        return el.dep + el.racnt;
      } else {
        // Put the stack back to heap, as a known wastie, so also lb increased.
        uint8_t nlow = el.lb + 1;
        if (nlow < ub) {
          heap.add(HeapElement<MixedStack>(s, el.dep, nlow, el.racnt,
                                           el.flips_processed, true));
        }
        continue;
      }
    }

    // Position that will form a join with the top pancake.
    // In other words a flip of size join_pos[i] will make a join.
    // There are always at most two such positions. Either or both of
    // join_pos[i] may be 0 in which case this is not a join.
    // join_pos[0] creates an upside-down burnt pancake, while join_pos[1]
    // always a normally oriented one.
    uint8_t join_pos[2]{0, 0};
    if (s.val(0) > 0 && (!s.bur(0) || !s.ori(0))) {
      uint8_t pos = s._where_is[s.val(0) - 1];
      if (!s.bur(pos) || s.ori(pos)) {
        join_pos[0] = pos;
      }
    }
    {
      uint8_t pos =
          (s.val(0) < s.size() - 1 ? s._where_is[s.val(0) + 1] : s.size());
      if ((!s.bur(0) || s.ori(0)) &&
          (pos == s.size() || (!s.bur(pos) || !s.ori(pos)))) {
        join_pos[1] = pos;
      }
    }

    if (el.flips_processed == HeapElement<MixedStack>::FLIPS_NONE) {
      for (int i = 0; i < 2; ++i) {
        int pos = join_pos[i];
        if (pos == 0) {
          continue;
        }
        bool new_ori = (i == 0);
#ifdef DEBUG_PRINT
        std::cout << "Doing join-flip at pos: " << (int)pos << std::endl;
#endif
        joins++;
        MixedStack ns = s.join_flip(pos, new_ori);
        heap.add(HeapElement<MixedStack>(ns, el.dep + 1, el.lb, el.racnt - 1,
                                         HeapElement<MixedStack>::FLIPS_NONE,
                                         el.known_wastie));
      }
    } else if (el.flips_processed == HeapElement<MixedStack>::FLIPS_JOINS) {
      uint8_t ndep = el.dep + 1;
      uint8_t nracnt = el.racnt;
      uint8_t nlow = ndep + nracnt;
      if (nlow < ub) {
        // Break-joins
        if (s.val(0) > 0 && (!s.bur(0) || !s.ori(0))) {
          uint8_t pos = s._where_is[s.val(0) - 1];
          if (s.bur(pos) && !s.ori(pos)) {
            break_joins++;
            MixedStack ns = s.break_join(pos);
            check_greedo_and_add_to_heap(&ub, ns, ndep, nlow, nracnt);
          }
        }
        if (s.val(0) < s.size() - 1 && (!s.bur(0) || s.ori(0))) {
          uint8_t pos = s._where_is[s.val(0) + 1];
          if (s.bur(pos) && s.ori(pos)) {
            break_joins++;
            MixedStack ns = s.break_join(pos);
            check_greedo_and_add_to_heap(&ub, ns, ndep, nlow, nracnt);
          }
        }
        // Neutral wastes
        for (size_t i = 1; i <= s.size(); i++) // flip top i pancakes
        {
          if (i == join_pos[0] || i == join_pos[1]) {
            continue;
          }
#ifdef DEBUG_PRINT
          std::cout << "Doing neutral-waste at pos: " << (int)i << std::endl;
#endif
          neutral_wastes++;
          MixedStack ns = s.waste_flip(i);
          check_greedo_and_add_to_heap(&ub, ns, ndep, nlow, nracnt);
        }
      }
    } else if (el.dep + el.racnt + 2 < ub) {
      // Breaks
      uint8_t ndep = el.dep + 1;
      uint8_t nracnt = el.racnt + 1;
      uint8_t nlow = ndep + nracnt;
      uint8_t orig_size = s.orig_size();
      for (uint8_t orpos = 2; orpos <= orig_size; ++orpos) {
#ifdef DEBUG_PRINT
        std::cout << "Doing break at original pos: " << (int)orpos << std::endl;
#endif
        MixedStack ns = s.flip_in_orig(orpos);
        // Check if it was a break
        if (ns.size() <= s.size()) {
          continue;
        }
        heap.add(HeapElement<MixedStack>(ns, ndep, nlow, nracnt,
                                         HeapElement<MixedStack>::FLIPS_NONE,
                                         false));
        breaks++;
      }
    }
    if (el.flips_processed != HeapElement<MixedStack>::FLIPS_NON_NEGATIVE) {
      // Put the stack back to heap, with higher FlipsProcessed.
      uint8_t nlow = el.lb + (el.known_wastie ? 0 : 1);
      if (nlow < ub) {
        HeapElement<MixedStack>::FlipsProcessed next_fp =
            next_fp_list[el.flips_processed];
#ifdef DEBUG_PRINT
        std::cout << "Adding to heap: " << s << " flips processed " << next_fp
                  << " dep : " << (int)el.dep << std::endl;
#endif
        heap.add(HeapElement<MixedStack>(s, el.dep, nlow, el.racnt, next_fp,
                                         false, el.ms));
      }
    }
  }
  return ub;
}

// start the A*search
int count_dist(Stack s, int ub) {
  heap.reset();

#ifdef DEBUG_PRINT
  static int64_t prev_flip_cnt = 0;
  int64_t flip_diff = MixedStack::flip_cnt - prev_flip_cnt;
  std::cout << "Flips done: " << flip_diff << std::endl;
  std::cout << "------------------------------------" << std::endl
            << "Trying " << s << std::endl;
  prev_flip_cnt = MixedStack::flip_cnt;
#endif

  s.bottom_compress();

  MixedStack ms{s};
  ms.compress();

  uint8_t racnt = ms.size();
  if (racnt == ub) {
    // Lower bound (remaining adjacencies) is equal to upper bound.
    return ub;
  }
  heap.add(HeapElement<MixedStack>(ms, 0, racnt, racnt));
  return asearch(ub);
}

// Depth-first search through the space of stacks, "depth" is the size -
// starting at START and ending at finaln. If we know from previous
// calculations exactly how many flips it needs, exact_val is set to this
// value, otherwise it is negative
void dfs_candidates(Stack s, int ub, int exact_val) {
  slog.log_tried_candidate(START);

  int dst = exact_val;
  // If this stack is sortable with less than reqmin steps, then stacks of
  // size finaln generated from it will be sortable with less than minwr steps
  // making them uninteresting.
  int reqmin = minwr - 2 * (finaln - s.size());
  if (ub < reqmin) {
    return;
  }
  if (dst < 0) {
    dst = count_dist(s, ub);
  }
  if (dst < reqmin) {
    return;
  }
  slog.log_stack(s, dst);

  if ((int)s.size() == finaln) {
    return;
  }

  // add pancake len to the end and backtrack on the resulting stack
  Stack extended = s.extend();
  dfs_candidates(extended, dst, dst);
  // move pancake len to top and backtrack on the resulting stack
  Stack ns = extended.flip(extended.size());
  dfs_candidates(ns, dst + 1, -1);
  // try all possible flips and backtrack on the resulting stack
  for (std::size_t i = 2; i < ns.size(); i++) {
    dfs_candidates(ns.flip(i), dst + 2, -1);
  }
}

// generate all stacks of size len and send the ones from modeq'th of frac
// parts to processing
void gen_cand(int len) {
  std::vector<uint8_t> svec;
  for (int i = 0; i < len; ++i) {
    svec.push_back(i);
  }
  // gccnt is the number of generated stacks modulo frac
  for (int gccnt = 0;; gccnt++) {
    if (gccnt == frac) {
      gccnt = 0;
    }
    if (gccnt == modeq) {
      slog.log_starting_stack();
      dfs_candidates(Stack(svec), STARTUB, -1);
    }
    if (!std::next_permutation(svec.begin(), svec.end())) {
      break;
    }
  }
}

int main(int argc, char *argv[]) {
  // process parameters
  if (argc < 4) {
    std::cerr
        << "Parameters: n minwr maxwr [frac modeq]\n Program determines "
           "stacks of size n with required number of flips between minwr and "
           "maxwr incl. .\n If desired, only 1/frac of stacks are tried; "
           "modeq "
           "tells which part among 0...frac-1"
        << std::endl;
    return 0;
  }
  finaln = atoi(argv[1]);
  if (finaln > MAX_SIZE) {
    std::cerr << "Number of pancakes is too large (must be at most " << MAX_SIZE
              << ")." << std::endl;
    return 1;
  }
  if (finaln < START) {
    std::cerr << "Number of pancakes must be larger than " << START << "."
              << std::endl;
    return 1;
  }
  minwr = atoi(argv[2]);
  maxwr = atoi(argv[3]);
  frac = 1;
  modeq = 0;
  if (argc >= 5) {
    frac = atoi(argv[4]);
  }
  if (argc >= 6) {
    modeq = atoi(argv[5]);
  }
  if (frac <= 0) {
    std::cerr << "Frac needs to be a positive integer" << std::endl;
    return 1;
  }
  if (modeq < 0 || modeq >= frac) {
    std::cerr << "Modeq must be among 0, 1, ... frac-1" << std::endl;
    return 1;
  }

  MixedStack::precompute();

  GreedosRead reader;
  reader.init(1, 12);
  greedos.push_back(GreedoSet{});
  for (int i = 1; i <= 12; ++i) {
    greedos.push_back(reader.read(i));
  }

  if (!slog.init(finaln, minwr, maxwr, frac, modeq)) {
    return 1;
  }

  // run
  gen_cand(START);

  // write the statistics to files .time	and .scnt
  slog.write_stats(MixedStack::flip_cnt, BucketedQueue<MixedStack>::heap_adds,
                   BucketedQueue<MixedStack>::maxheapsize,
                   GreedoSet::check_cnt);
  slog.write_stack_counts(START);

  std::cerr << std::endl;
  std::cerr << "Mixed flips:" << MixedStack::flip_cnt
            << " mixed compressions: " << MixedStack::compress_cnt << std::endl;
  for (int i = 0; i <= 12; ++i) {
    std::cerr << gr_check_cnt[i] << " ";
  }
  std::cerr << std::endl;
  std::cerr << "joins " << joins << "  neutral wastes " << neutral_wastes
            << "  break_joins " << break_joins << "  breaks " << breaks
            << std::endl;
  std::cerr << "greedos found " << greedos_found << std::endl;

  return 0;
}
