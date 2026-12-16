/* Private stable pointer sorts. Positive rank puts the first item first. */
typedef struct {
  size_t start, length;
} run;

/* Exponential search followed by binary search. Include ties only when
 * consuming the left run. */
static size_t gallop(population *p, entity **a, size_t n, entity *key, int left)
{
  size_t lo = 0, hi = 1;
  while (hi < n && rank_sign(p, a[hi-1], key) >= !left) {
    lo = hi;
    hi *= 2;
  }
  if (hi > n) hi = n;
  while (lo < hi) {
    size_t mid = lo + (hi-lo)/2;
    if (rank_sign(p, a[mid], key) >= !left) lo = mid+1;
    else hi = mid;
  }
  return lo;
}

/* Copy only the left run. The untouched right suffix is already in place. */
static void join_runs(population *p, entity **tmp, size_t start, size_t mid,
                      size_t end, size_t *threshold)
{
  entity **a = p->entity_iarray;
  size_t i = 0, j = mid, out = start, len = mid-start, streak = 0;
  int previous = 0;
  if (rank_sign(p, a[mid-1], a[mid]) >= 0) return;
  memcpy(tmp, a+start, len*sizeof(*a));
  while (i < len && j < end) {
    int left = rank_sign(p, tmp[i], a[j]) >= 0;
    a[out++] = left ? tmp[i++] : a[j++];
    if (!threshold) continue;
    streak = left == previous ? streak+1 : 1;
    previous = left;
    if (streak >= *threshold && i < len && j < end) {
      size_t count;
      if (left) {
        count = gallop(p, tmp+i, len-i, a[j], 1);
        memcpy(a+out, tmp+i, count*sizeof(*a));
        i += count;
      } else {
        count = gallop(p, a+j, end-j, tmp[i], 0);
        memmove(a+out, a+j, count*sizeof(*a));
        j += count;
      }
      out += count;
      if (count < 7) ++*threshold;
      else if (*threshold > 1) --*threshold;
      streak = 0;
    }
  }
  if (i < len) memcpy(a+out, tmp+i, (len-i)*sizeof(*a));
}

static void merge_sort(population *p, entity **tmp, size_t n)
{
  size_t width, start;
  for (width = 1; width < n; width *= 2)
    for (start = 0; start+width < n; start += 2*width) {
      size_t end = start+2*width;
      join_runs(p, tmp, start, start+width, end < n ? end : n, NULL);
    }
}

static size_t natural_run(population *p, size_t start, size_t n, size_t minimum)
{
  entity **a = p->entity_iarray;
  size_t end = start+1;
  if (end < n) {
    int reverse = rank_sign(p, a[end], a[start]) > 0;
    ++end;
    while (end < n && (rank_sign(p, a[end], a[end-1]) > 0) == reverse) ++end;
    if (reverse) {
      size_t i = start, j = end-1;
      while (i < j) {
        entity *x = a[i];
        a[i++] = a[j];
        a[j--] = x;
      }
    }
  }
  /* Binary insertion after equals preserves the original tie order. */
  while (end < n && end-start < minimum) {
    size_t lo = start, hi = end;
    entity *x = a[end];
    while (lo < hi) {
      size_t m = lo + (hi-lo)/2;
      if (rank_sign(p, x, a[m]) > 0) hi = m;
      else lo = m+1;
    }
    memmove(a+lo+1, a+lo, (end-lo)*sizeof(*a));
    a[lo] = x;
    ++end;
  }
  return end;
}

static void tim_sort(population *p, entity **tmp, size_t n)
{
  /* After collapse every two levels more than double the run length.
   * Population sizes are signed int. Leave room for the incoming run. */
  run stack[2*sizeof(int)*CHAR_BIT+1];
  size_t count = 0, minimum = n, extra = 0, start = 0, threshold = 7;
  while (minimum >= 64) {
    extra |= minimum & 1;
    minimum >>= 1;
  }
  while (start < n) {
    size_t end = natural_run(p, start, n, minimum+extra);
    stack[count].start = start;
    stack[count++].length = end-start;
    start = end;
    while (count > 1) {
      size_t k = count-2;
      if (start == n ||
          (k && stack[k-1].length <= stack[k].length + stack[k+1].length) ||
          (k > 1 && stack[k-2].length <= stack[k-1].length + stack[k].length)) {
        if (k && stack[k-1].length < stack[k+1].length) --k;
      } else if (stack[k].length > stack[k+1].length) break;
      stack[k].length += stack[k+1].length;
      join_runs(p, tmp, stack[k].start, stack[k+1].start,
                stack[k].start+stack[k].length, &threshold);
      if (k+2 < count) stack[k+1] = stack[k+2];
      --count;
    }
  }
}
