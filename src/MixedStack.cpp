#include "MixedStack.h"

#include <algorithm>

using std::size_t;

uint64_t MixedStack::flip_cnt = 0;
uint64_t MixedStack::compress_cnt = 0;
MixedStack::arr_type MixedStack::precomp_flip_bur;
MixedStack::arr_type MixedStack::precomp_flip_ori;
MixedStack::arr_type MixedStack::precomp_flip_bur_join;
MixedStack::arr_type MixedStack::precomp_flip_ori_join;

namespace {

uint32_t precompute_flip(uint32_t s, int pos, bool invert) {
  uint32_t val = 0;
  for (int i = 0; i < pos; ++i) {
    uint32_t new_bit = invert ? !(s & 1) : (s & 1);
    s >>= 1;
    val <<= 1;
    val += new_bit;
  }
  // The part that was not flipped.
  val += (s << pos);
  return val;
}

uint32_t precompute_flip_with_join(uint32_t s, int pos, bool invert, int size) {
  uint32_t val = 0;
  s >>= 1;
  for (int i = 1; i < pos; ++i) {
    uint32_t new_bit = invert ? !(s & 1) : (s & 1);
    s >>= 1;
    val <<= 1;
    val += new_bit;
  }
  // The merged pancake is set to 1
  if (pos < size) {
    s |= 1;
  }
  // The part that was not flipped.
  val += (s << (pos - 1));
  return val;
}

MixedStack::arr_type precompute_single(bool invert, bool join) {
  MixedStack::arr_type result{};
  result.resize(1 << (MAX_BITMAP_PRECOMP + 1));
  for (std::vector<uint32_t> &rv : result) {
    rv.resize(MAX_BITMAP_PRECOMP + 1);
  }
  for (int size = 1; size <= MAX_BITMAP_PRECOMP; ++size) {
    for (uint32_t s = 0; s < (1U << size); ++s) {
      int id = (1U << size) + s;
      // Flip of size pos.
      for (int pos = 1; pos <= size; ++pos) {
        result[id][pos] = join ? precompute_flip_with_join(s, pos, invert, size)
                               : precompute_flip(s, pos, invert);
      }
    }
  }
  return result;
}
} // namespace

void MixedStack::compress() {
  compress_cnt++;

  bool keep_val[MAX_SIZE];
  bool keep_pos[MAX_SIZE];
  bool new_bur[MAX_SIZE];
  bool new_ori[MAX_SIZE];

  keep_pos[0] = true;
  keep_val[_val[0]] = true;
  // 0 - no block, 1 increasing block, -1 decreasing block
  int prev_diff = 0;
  for (size_t i = 1; i < size(); ++i) {
    bool keep = true;
    if (prev_diff >= 0 && _val[i] == _val[i - 1] + 1) {
      keep = false;
      new_bur[i - 1] = true;
      new_ori[i - 1] = false;
      prev_diff = 1;
    } else if (prev_diff <= 0 && _val[i] == _val[i - 1] - 1) {
      keep = false;
      new_bur[i - 1] = true;
      new_ori[i - 1] = true;
      prev_diff = -1;
    } else {
      new_bur[i - 1] = false;
      new_ori[i - 1] = false;
      prev_diff = 0;
    }
    keep_pos[i] = keep;
    keep_val[_val[i]] = keep;
  }
  new_bur[size() - 1] = false;
  new_ori[size() - 1] = false;
  // compress positions
  int new_len = 0;
  _bur = _ori = 0;
  uint8_t cur_bs = 0;
  for (size_t op = 0; op < size(); op++) {
    if (keep_pos[op]) {
      _val[new_len] = _val[op];
      _bur |= (new_bur[op] ? 1 : 0) << new_len;
      _ori |= (new_ori[op] ? 1 : 0) << new_len;
      if (new_len > 0) {
        _block_size[new_len - 1] = cur_bs;
        cur_bs = 0;
      }
      new_len++;
    }
    cur_bs++;
  }
  if (new_len > 0) {
    _block_size[new_len - 1] = cur_bs;
  }
  size_t old_len = size();
  _len = new_len;
  size_t val_map[MAX_SIZE];
  // compress values
  for (size_t ov = 0, nv = 0; ov < old_len; ov++) {
    val_map[ov] = nv;
    if (keep_val[ov]) {
      nv++;
    }
  }
  for (size_t i = 0; i < size(); i++) {
    _val[i] = val_map[_val[i]];
    _where_is[_val[i]] = i;
  }
}

void MixedStack::compress_old() {
  while (true) {
    // Position of the first pancake of the adjacency.
    size_t adj = size();
    for (size_t i = 0; i < size(); ++i) {
      if (is_adj(i)) {
        adj = i;
        break;
      }
    }
    if (adj == size()) {
      break;
    }

    uint32_t new_bur = 0;
    uint32_t new_ori = 0;

    uint8_t val_adj = _val[adj];
    if (adj < size() - 1) {
      val_adj = std::min(val_adj, _val[adj + 1]);
    }
    for (size_t i = 0; i < adj; ++i) {
      if (_val[i] > val_adj) {
        _val[i]--;
      }
      new_bur += (bur(i) << i);
      new_ori += (ori(i) << i);
    }
    new_bur += (1 << adj);
    if (_val[adj] > val_adj) {
      new_ori += (1 << adj);
    }
    _val[adj] = val_adj;
    for (size_t i = adj + 1; i < size() - 1; ++i) {
      uint8_t new_val = _val[i + 1];
      if (new_val > val_adj) {
        new_val--;
      }
      _val[i] = new_val;
      new_bur += (bur(i + 1) << i);
      new_ori += (ori(i + 1) << i);
    }
    _len--;
    _bur = new_bur;
    _ori = new_ori;
  }
  for (size_t i = 0; i < size(); i++) {
    _where_is[_val[i]] = i;
  }
}

MixedStack MixedStack::flip(size_t prefix_size) const {
  flip_cnt++;
  if (prefix_size == size()) {
    size_t new_size = size();
    if (_val[0] == size() - 1 && (!bur(0) || ori(0))) {
      new_size--;
    }
    MixedStack result(new_size);
    for (size_t i = 0; i < new_size; ++i) {
      size_t old_pos = size() - i - 1;
      result._val[i] = _val[old_pos];
      result._block_size[i] = _block_size[old_pos];
    }
    if (new_size < size()) {
      result._bur = precomp_flip_bur_join[_bur + (1 << size())][prefix_size];
      result._ori = precomp_flip_ori_join[_ori + (1 << size())][prefix_size];
    } else {
      result._bur = precomp_flip_bur[_bur + (1 << size())][prefix_size];
      result._ori = precomp_flip_ori[_ori + (1 << size())][prefix_size];
    }
    result.update_where_is();
    return result;
  }
  // Is an adjacency created?
  bool new_adj = false;
  bool new_ori = false;
  if (_val[0] == _val[prefix_size] - 1 && (!bur(0) || ori(0)) &&
      (!bur(prefix_size) || !ori(prefix_size))) {
    new_adj = true;
    new_ori = false;
  }
  if (_val[0] == _val[prefix_size] + 1 && (!bur(0) || !ori(0)) &&
      (!bur(prefix_size) || ori(prefix_size))) {
    new_adj = true;
    new_ori = true;
  }
  size_t new_size = size() - (size_t)new_adj;

  if (new_adj) {
    MixedStack result(new_size);
    uint8_t adj_val = std::min(_val[0], _val[prefix_size]);
    for (size_t i = 0; i < prefix_size - 1; ++i) {
      size_t old_pos = prefix_size - i - 1;
      uint8_t new_val = _val[old_pos];
      if (new_val > adj_val) {
        new_val--;
      }
      result._val[i] = new_val;
      result._block_size[i] = _block_size[old_pos];
    }
    // The merged pancake
    result._val[prefix_size - 1] = adj_val;
    result._block_size[prefix_size - 1] =
        _block_size[0] + _block_size[prefix_size];
    for (size_t i = prefix_size; i < new_size; ++i) {
      uint8_t new_val = _val[i + 1];
      if (new_val > adj_val) {
        new_val--;
      }
      result._val[i] = new_val;
      result._block_size[i] = _block_size[i + 1];
    }
    result._bur = precomp_flip_bur_join[_bur + (1 << size())][prefix_size];
    result._ori = precomp_flip_ori_join[_ori + (1 << size())][prefix_size];
    if (!new_ori) {
      result._ori -= (1 << (prefix_size - 1));
    }
    result.update_where_is();
    return result;
  }

  MixedStack result = *this;
  for (size_t i = 0; i < prefix_size; ++i) {
    size_t old_pos = prefix_size - i - 1;
    result._val[i] = _val[old_pos];
    result._block_size[i] = _block_size[old_pos];
  }
  result._bur = precomp_flip_bur[_bur + (1 << size())][prefix_size];
  result._ori = precomp_flip_ori[_ori + (1 << size())][prefix_size];
  result.update_where_is();
  return result;
}

MixedStack MixedStack::join_flip(size_t prefix_size, bool new_ori) const {
  flip_cnt++;
  size_t new_size = size() - 1;
  if (prefix_size == size()) {
    MixedStack result(new_size);
    for (size_t i = 0; i < new_size; ++i) {
      size_t old_pos = size() - i - 1;
      result._val[i] = _val[old_pos];
      result._block_size[i] = _block_size[old_pos];
    }
    result._bur = precomp_flip_bur_join[_bur + (1 << size())][prefix_size];
    result._ori = precomp_flip_ori_join[_ori + (1 << size())][prefix_size];
    result.update_where_is();
    return result;
  }

  MixedStack result(new_size);
  uint8_t adj_val = std::min(_val[0], _val[prefix_size]);
  for (size_t i = 0; i < prefix_size - 1; ++i) {
    size_t old_pos = prefix_size - i - 1;
    uint8_t new_val = _val[old_pos];
    if (new_val > adj_val) {
      new_val--;
    }
    result._val[i] = new_val;
    result._block_size[i] = _block_size[old_pos];
  }
  // The merged pancake
  result._val[prefix_size - 1] = adj_val;
  result._block_size[prefix_size - 1] =
      _block_size[0] + _block_size[prefix_size];
  for (size_t i = prefix_size; i < new_size; ++i) {
    uint8_t new_val = _val[i + 1];
    if (new_val > adj_val) {
      new_val--;
    }
    result._val[i] = new_val;
    result._block_size[i] = _block_size[i + 1];
  }
  result._bur = precomp_flip_bur_join[_bur + (1 << size())][prefix_size];
  result._ori = precomp_flip_ori_join[_ori + (1 << size())][prefix_size];
  if (!new_ori) {
    result._ori -= (1 << (prefix_size - 1));
  }
  result.update_where_is();
  return result;
}

MixedStack MixedStack::waste_flip(size_t prefix_size) const {
  flip_cnt++;
  MixedStack result = *this;
  std::reverse(&result._val[0], &result._val[prefix_size]);
  std::reverse(&result._block_size[0], &result._block_size[prefix_size]);
  for (size_t i = 0; i < prefix_size; ++i) {
    result._where_is[result._val[i]] = i;
  }
  result._bur = precomp_flip_bur[_bur + (1 << size())][prefix_size];
  result._ori = precomp_flip_ori[_ori + (1 << size())][prefix_size];
  return result;
}

MixedStack MixedStack::flip_in_orig(size_t prefix_size) const {
  uint8_t new_ps = 0;
  uint8_t block_sum = 0;
  while (block_sum < prefix_size) {
    block_sum += _block_size[new_ps];
    new_ps++;
  }
  // Non-breaking flip -> just flip it.
  if (block_sum == prefix_size) {
    return flip(new_ps);
  }
  // Expand pancake new_ps - 1 and then flip.
  uint8_t split_pos = new_ps - 1;
  uint8_t split_val = _val[split_pos];
  MixedStack exp_stack{_len + 1};
  uint8_t *new_val = exp_stack._val;
  uint8_t *new_bs = exp_stack._block_size;
  for (size_t i = 0; i < split_pos; ++i) {
    new_val[i] = _val[i] + ((_val[i] > split_val) ? 1 : 0);
    new_bs[i] = _block_size[i];
  }
  uint32_t new_bur = (_bur & ((1 << split_pos) - 1));
  uint32_t new_ori = (_ori & ((1 << split_pos) - 1));
  uint32_t split_ori = ((_ori >> split_pos) & 1);
  new_val[split_pos] = split_val + split_ori;
  new_val[split_pos + 1] = split_val + (1 - split_ori);
  new_bs[split_pos + 1] = block_sum - prefix_size;
  new_bs[split_pos] = _block_size[split_pos] - new_bs[split_pos + 1];
  if (new_bs[split_pos] > 1) {
    new_bur += (1 << split_pos);
    new_ori += (split_ori << split_pos);
  }
  if (new_bs[split_pos + 1] > 1) {
    new_bur += (1 << (split_pos + 1));
    new_ori += (split_ori << (split_pos + 1));
  }
  for (size_t i = split_pos + 1; i < _len; ++i) {
    new_val[i + 1] = _val[i] + ((_val[i] > split_val) ? 1 : 0);
    new_bs[i + 1] = _block_size[i];
  }
  new_bur += ((_bur >> (split_pos + 1)) << (split_pos + 2));
  new_ori += ((_ori >> (split_pos + 1)) << (split_pos + 2));
  exp_stack._bur = new_bur;
  exp_stack._ori = new_ori;
  // exp_stack  doesn't have where_is set, but that will be fixed by flip()
  return exp_stack.flip(new_ps);
}

MixedStack MixedStack::break_join(std::size_t prefix_size) const {
  uint8_t broken_size = _block_size[prefix_size];
  uint8_t top_size = _block_size[0];

  // We need to set the burnedness and orientations before the flip because of
  // the case when the top is the largest pancake and it's unburnt - the flip
  // would then shrink the stack, but this is wrong.
  MixedStack tmp = *this;
  tmp._block_size[prefix_size]--;
  tmp._block_size[0]++;
  // The prefix_size after the flip is always burnt, so we set the top as burnt.
  tmp._bur |= 1;
  // The flip sets the top pancake to burnt (because prefix_size was burnt
  // before flip). If the new top is not burnt, subtract one.
  uint8_t top_diff = (broken_size == 2 ? 1 : 0);
  tmp._bur -= (top_diff << prefix_size);
  // Orientations are set by the flip correctly, unless the top was unburnt, in
  // which case we need to set its orientation.
  if (top_size == 1) {
    tmp._ori -= (tmp._ori & 1);
    // The new orientation is the original orientation inverted.
    if (tmp.ori(prefix_size)) {
      tmp._ori += 1;
    }
  }

  MixedStack result = tmp.flip(prefix_size + 1);
  return result;
}

uint8_t MixedStack::orig_size() const {
  uint8_t res = 0;
  for (size_t i = 0; i < size(); ++i) {
    res += _block_size[i];
  }
  return res;
}

std::ostream &operator<<(std::ostream &out, const MixedStack &stack) {
  for (size_t i = 0; i < stack.size(); ++i) {
    if (stack.bur(i)) {
      out << (stack.ori(i) ? '-' : '_');
    }
    out << (int)stack._val[i] << " ";
  }
  out << "     block sizes: ";
  for (size_t i = 0; i < stack.size(); ++i) {
    out << (int)stack._block_size[i] << " ";
  }
  return out;
}

bool MixedStack::flip_makes_adjacency(size_t prefix_size) {
  if (prefix_size == size()) {
    return _val[0] == size() - 1 && (!bur(0) || ori(0));
  }

  size_t pos = prefix_size;
  if (_val[0] == _val[pos] - 1 && (!bur(0) || ori(0)) &&
      (!bur(pos) || !ori(pos))) {
    return true;
  }
  if (_val[0] == _val[pos] + 1 && (!bur(0) || !ori(0)) &&
      (!bur(pos) || ori(pos))) {
    return true;
  }
  return false;
}

bool MixedStack::is_adj(size_t pos) {
  if (pos == size() - 1) {
    return _val[pos] == size() - 1 && (!bur(pos) || !ori(pos));
  }

  if (_val[pos] == _val[pos + 1] - 1 && (!bur(pos) || !ori(pos)) &&
      (!bur(pos + 1) || !ori(pos + 1))) {
    return true;
  }
  if (_val[pos] == _val[pos + 1] + 1 && (!bur(pos) || ori(pos)) &&
      (!bur(pos + 1) || ori(pos + 1))) {
    return true;
  }
  return false;
}

bool MixedStack::is_ori_compatible(uint16_t ori_bitmap) const {
  return (ori_bitmap & _bur) == (_ori & _bur);
}

uint32_t MixedStack::get_index() const { return Stack::perm2index(_len, _val); }

void MixedStack::precompute() {
  precomp_flip_bur = precompute_single(false, false);
  precomp_flip_ori = precompute_single(true, false);
  precomp_flip_bur_join = precompute_single(false, true);
  precomp_flip_ori_join = precompute_single(true, true);
}
