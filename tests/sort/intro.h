/* Adapted from the supplied sort.c. Sort original positions while the
 * rank array is immutable, then apply the resulting permutation once. */
static int intro_before(population *p, int a, int b)
{
  int sign = rank_sign(p, p->entity_iarray[a], p->entity_iarray[b]);
  return sign ? sign > 0 : a < b;
}

static void intro_swap(int *a, int *b)
{
  int tmp = *a;
  *a = *b;
  *b = tmp;
}

static void intro_insert(population *p, int *a, int n)
{
  int i;
  for (i = 1; i < n; ++i) {
    int key = a[i], j = i;
    while (j && intro_before(p, key, a[j-1])) {
      a[j] = a[j-1];
      --j;
    }
    a[j] = key;
  }
}

/* Only form child indices when the node has at least one child. */
static void intro_sift(population *p, int *a, int n, int root)
{
  while (root < n/2) {
    int child = 2*root+1;
    if (child+1 < n && intro_before(p, a[child], a[child+1])) ++child;
    if (!intro_before(p, a[root], a[child])) break;
    intro_swap(a+root, a+child);
    root = child;
  }
}

static void intro_heap(population *p, int *a, int n)
{
  int i;
  for (i = n/2; i > 0; --i) intro_sift(p, a, n, i-1);
  while (n > 1) {
    --n;
    intro_swap(a, a+n);
    intro_sift(p, a, n, 0);
  }
}

static int intro_partition(population *p, int *a, int n)
{
  int last = n-1, mid = last/2, i = 0, j;
  int ab = intro_before(p, a[0], a[mid]);
  int pivot;
  if (ab != intro_before(p, a[0], a[last])) pivot = 0;
  else if (ab == intro_before(p, a[mid], a[last])) pivot = mid;
  else pivot = last;
  intro_swap(a+pivot, a+last);
  for (j = 0; j < last; ++j)
    if (intro_before(p, a[j], a[last])) intro_swap(a+i++, a+j);
  intro_swap(a+i, a+last);
  return i;
}

static void intro_range(population *p, int *a, int n, int depth)
{
  /* The original tests right-left > 16 with inclusive endpoints. */
  while (n > 17) {
    int pivot, right;
    if (!depth) {
      ++stats.heaps;
      intro_heap(p, a, n);
      return;
    }
    --depth;
    pivot = intro_partition(p, a, n);
    right = n-pivot-1;
    if (pivot < right) {
      intro_range(p, a, pivot, depth);
      a += pivot+1;
      n = right;
    } else {
      intro_range(p, a+pivot+1, right, depth);
      n = pivot;
    }
  }
  intro_insert(p, a, n);
}

static void intro_sort(population *p, int *a, int n, int force_heap)
{
  entity **items = p->entity_iarray;
  int i, depth = 0;
  for (i = n; i > 1; i >>= 1) depth += 2;
  for (i = 0; i < n; ++i) a[i] = i;
  intro_range(p, a, n, force_heap ? 0 : depth);

  /* Each cycle moves a source into its destination. Mark completed
   * positions as fixed points, without allocating a second array. */
  for (i = 0; i < n; ++i) {
    int j = i;
    entity *saved;
    if (a[i] == i) continue;
    saved = items[i];
    while (a[j] != i) {
      int next = a[j];
      items[j] = items[next];
      a[j] = j;
      j = next;
    }
    items[j] = saved;
    a[j] = j;
  }
}
