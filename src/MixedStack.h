#pragma once

#include <array>
#include <cinttypes>
#include <cstddef>
#include <iostream>
#include <vector>

#include "BurntStack.h"
#include "Stack.h"
#include "constants.h"

class MixedStack {
public:
  // statistics
  static uint64_t flip_cnt;
  static uint64_t compress_cnt;

  explicit MixedStack(const std::vector<uint8_t> &unburnt)
      : _len(unburnt.size()) {
    for (std::size_t i = 0; i < _len; ++i) {
      _val[i] = unburnt[i];
      _where_is[_val[i]] = i;
    }
  }

  explicit MixedStack(const Stack &unburnt) : _len(unburnt.size()) {
    for (std::size_t i = 0; i < _len; ++i) {
      _val[i] = unburnt.val(i);
      _where_is[_val[i]] = i;
    }
  }

  explicit MixedStack(std::size_t size) : _len{size} {}

  ~MixedStack() {}

  std::size_t size() const { return _len; }

  bool bur(std::size_t i) const { return _bur & (1 << i); }

  bool ori(std::size_t i) const { return _ori & (1 << i); }

  uint8_t val(std::size_t i) const { return _val[i]; }

  // Returns the result of a prefix flip. If an adjacency appears, compress it.
  MixedStack flip(std::size_t prefix_size) const;

  // Same as flip, but we know it will be a join.
  MixedStack join_flip(std::size_t prefix_size, bool new_ori) const;

  // Same as flip, but we know it will be a waste.
  MixedStack waste_flip(std::size_t prefix_size) const;

  // Returns the result of a prefix flip. The prefix size refers to the
  // original stack. If an adjacency appears, compress it.
  MixedStack flip_in_orig(std::size_t prefix_size) const;

  // Returns the result of a break-join flip. The burnt pancake on position
  // prefix_size is broken into the bottom pancake and the rest. The bottom
  // pancake needs to be guaranteed to form a block with the top pancake.
  // The resulting stack size remains the same.
  MixedStack break_join(std::size_t prefix_size) const;

  // Returns true if the prefix_size flip will create an adjacency.
  bool flip_makes_adjacency(std::size_t prefix_size);

  friend std::ostream &operator<<(std::ostream &out, const MixedStack &stack);

  // Compresses the stack by merging adjacencies. The stack must be unburnt.
  void compress();

  void compress_old();

  uint32_t get_index() const;

  uint8_t orig_size() const;

  // For a BurntStack decides if orientations, where present, are the same.
  bool is_ori_compatible(uint16_t ori_bitmap) const;

  uint32_t clamp(uint32_t val) const { return (val & ((1 << size()) - 1)); }

  bool equals(const MixedStack &s) const {
    if (size() != s.size() || clamp(_bur) != clamp(s._bur) ||
        clamp(_ori) != clamp(s._ori)) {
      std::cout << (int)_bur << " vs " << (int)s._bur << std::endl
                << (int)_ori << " vs " << (int)s._ori << std::endl;
      return false;
    }
    for (size_t i = 0; i < size(); ++i) {
      if (_val[i] != s._val[i] || _block_size[i] != s._block_size[i]) {
        return false;
      }
    }
    return true;
  }

  uint8_t _where_is[MAX_SIZE + 1];

  typedef std::vector<std::vector<uint32_t>> arr_type;

  static void precompute();

private:
  static arr_type precomp_flip_ori;
  static arr_type precomp_flip_ori_join;
  static arr_type precomp_flip_bur;
  static arr_type precomp_flip_bur_join;

  std::size_t _len;
  // Bitmap storing whether a pancake is burnt.
  uint32_t _bur = 0;
  // Bitmap storing whether a burnt pancake's orientation, 1 means upside down.
  uint32_t _ori = 0;
  uint8_t _val[MAX_SIZE + 1];
  // Block sizes in the original stack. This is 1 for unburnt pancake.
  uint8_t _block_size[MAX_SIZE + 1];

  // Is there an adjacency between positions pos and pos + 1?
  // The last pancake can also form an adjacency with the bottom of the stack.
  bool is_adj(size_t pos);

  void update_where_is() {
    for (size_t i = 0; i < size(); i++) {
      _where_is[_val[i]] = i;
    }
  }
};

std::ostream &operator<<(std::ostream &out, const MixedStack &stack);
