/*
 * ============================================================
 *  multithread_demo.c  –  pthread Multithreading Demo
 * ============================================================
 *
 *  HOW DATA IS SHARED BETWEEN THREADS
 *  -----------------------------------
 *  All threads in a process share the same virtual address space,
 *  so any global (or heap-allocated) variable is visible to every
 *  thread.  This programme uses three sharing strategies:
 *
 *  1. Read-only shared data
 *     The global array `g_data[]` is populated once by the main
 *     thread, then only READ by worker threads during the sum.
 *     No synchronisation is needed for pure reads.
 *
 *  2. Mutex-protected shared write  (Task 1 – Parallel Sum)
 *     Each thread accumulates a partial sum into a LOCAL variable,
 *     then adds that partial sum into the single global `g_total_sum`
 *     under the protection of `g_sum_mutex`.  Keeping the critical
 *     section tiny (one addition + one store) minimises contention.
 *
 *  3. Partitioned ownership  (Task 2 – Parallel Sort)
 *     The array is divided into non-overlapping halves.  Each sort
 *     thread owns its half exclusively, so NO mutex is needed.
 *     A merge step in the main thread (after both joins) combines
 *     the two sorted halves into one fully-sorted array.
 *
 *  Compile:  gcc -O2 -Wall -pthread -o multithread_demo multithread_demo.c
 *  Run:      ./multithread_demo
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>

/* ──────────────────────────────────────────────
   Constants
   ────────────────────────────────────────────── */
#define ARRAY_SIZE   1000000          /* 1 million integers               */
#define MAX_THREADS  64               /* upper limit on parallel sum       */
#define INT_RANGE    100000           /* random values in [0, INT_RANGE)   */

/* ──────────────────────────────────────────────
   Global shared data
   ────────────────────────────────────────────── */
static int      g_data[ARRAY_SIZE];  /* the one shared array              */
static long long g_total_sum  = 0;   /* accumulates partial sums (Task 1) */
static pthread_mutex_t g_sum_mutex = PTHREAD_MUTEX_INITIALIZER;

/* ──────────────────────────────────────────────
   Argument structs passed to worker threads
   ────────────────────────────────────────────── */

/* Task 1 – each thread receives a slice [start, end) of the array */
typedef struct {
    int  thread_index;               /* 0-based index, for display        */
    int  start;                      /* inclusive start index             */
    int  end;                        /* exclusive end index               */
} SumArgs;

/* Task 2 – each thread receives a slice to sort in-place */
typedef struct {
    int  thread_index;
    int *arr;                        /* pointer into g_data               */
    int  len;                        /* number of elements                */
} SortArgs;

/* ──────────────────────────────────────────────
   Utility: wall-clock time in seconds
   ────────────────────────────────────────────── */
static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* ──────────────────────────────────────────────
   Utility: populate array with random integers
   ────────────────────────────────────────────── */
static void fill_array(void)
{
    srand((unsigned)time(NULL));
    for (int i = 0; i < ARRAY_SIZE; i++)
        g_data[i] = rand() % INT_RANGE;
}

/* ──────────────────────────────────────────────
   Utility: verify array is sorted (used after Task 2)
   ────────────────────────────────────────────── */
static int is_sorted(const int *arr, int len)
{
    for (int i = 0; i < len - 1; i++)
        if (arr[i] > arr[i + 1]) return 0;
    return 1;
}

/* ============================================================
   TASK 1 – PARALLEL SUM
   ============================================================ */

/*
 * sum_worker
 * ----------
 * Thread function for Task 1.
 * Each thread:
 *   (a) computes a LOCAL partial sum for its slice — no lock needed.
 *   (b) adds the partial sum to g_total_sum under the mutex.
 *
 * Using a local accumulator and locking only once per thread keeps
 * contention to an absolute minimum.
 */
static void *sum_worker(void *arg)
{
    SumArgs  *a    = (SumArgs *)arg;
    long long  local = 0;

    printf("  [SUM  ] Thread #%d (tid=%lu) working on indices [%d, %d)\n",
           a->thread_index, (unsigned long)pthread_self(),
           a->start, a->end);

    /* Phase 1 – private accumulation (no lock) */
    for (int i = a->start; i < a->end; i++)
        local += g_data[i];

    /* Phase 2 – commit to global total (one lock acquisition) */
    pthread_mutex_lock(&g_sum_mutex);
    g_total_sum += local;
    pthread_mutex_unlock(&g_sum_mutex);

    return NULL;
}

/*
 * run_parallel_sum
 * ----------------
 * Prompts for the number of threads, spawns them, joins them, and
 * prints the result along with elapsed time.
 */
static void run_parallel_sum(void)
{
    int num_threads;
    printf("\nEnter number of threads for parallel sum (1-%d): ", MAX_THREADS);
    if (scanf("%d", &num_threads) != 1 || num_threads < 1 || num_threads > MAX_THREADS) {
        printf("Invalid input. Defaulting to 4 threads.\n");
        num_threads = 4;
    }

    /* Reset global sum */
    pthread_mutex_lock(&g_sum_mutex);
    g_total_sum = 0;
    pthread_mutex_unlock(&g_sum_mutex);

    pthread_t *tids  = malloc(num_threads * sizeof(pthread_t));
    SumArgs   *args  = malloc(num_threads * sizeof(SumArgs));
    if (!tids || !args) { perror("malloc"); free(tids); free(args); return; }

    int chunk = ARRAY_SIZE / num_threads;
    double t_start = now_sec();

    printf("\nSpawning %d thread(s)...\n", num_threads);
    for (int i = 0; i < num_threads; i++) {
        args[i].thread_index = i;
        args[i].start        = i * chunk;
        /* last thread takes any remainder */
        args[i].end          = (i == num_threads - 1) ? ARRAY_SIZE : (i + 1) * chunk;

        if (pthread_create(&tids[i], NULL, sum_worker, &args[i]) != 0) {
            perror("pthread_create");
            /* join already-created threads before aborting */
            for (int j = 0; j < i; j++) pthread_join(tids[j], NULL);
            free(tids); free(args);
            return;
        }
    }

    for (int i = 0; i < num_threads; i++)
        pthread_join(tids[i], NULL);

    double elapsed = now_sec() - t_start;

    printf("\n  ✓ Parallel sum with %d thread(s)\n", num_threads);
    printf("  Total sum   : %lld\n", g_total_sum);
    printf("  Time taken  : %.4f seconds\n", elapsed);

    free(tids);
    free(args);
}

/* ============================================================
   TASK 2 – PARALLEL SORT  (Quicksort on two halves)
   ============================================================ */

/* Standard in-place quicksort (recursive) */
static void quicksort(int *arr, int lo, int hi)
{
    if (lo >= hi) return;

    /* Median-of-three pivot to avoid O(n²) on sorted input */
    int mid  = lo + (hi - lo) / 2;
    if (arr[lo] > arr[mid]) { int t = arr[lo]; arr[lo] = arr[mid]; arr[mid] = t; }
    if (arr[lo] > arr[hi])  { int t = arr[lo]; arr[lo] = arr[hi];  arr[hi]  = t; }
    if (arr[mid] > arr[hi]) { int t = arr[mid]; arr[mid] = arr[hi]; arr[hi] = t; }

    int pivot = arr[mid];
    /* move pivot to end */
    arr[mid] = arr[hi];
    arr[hi]  = pivot;

    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        if (arr[j] <= pivot) {
            i++;
            int t = arr[i]; arr[i] = arr[j]; arr[j] = t;
        }
    }
    /* restore pivot */
    int t = arr[i + 1]; arr[i + 1] = arr[hi]; arr[hi] = t;
    int p = i + 1;

    quicksort(arr, lo, p - 1);
    quicksort(arr, p + 1, hi);
}

/*
 * merge_halves
 * ------------
 * Merges two adjacent sorted sub-arrays in-place using a temporary buffer.
 * Called by the main thread after both sort threads have been joined.
 */
static void merge_halves(int *arr, int left_len, int right_len)
{
    int   total = left_len + right_len;
    int  *tmp   = malloc(total * sizeof(int));
    if (!tmp) { perror("malloc"); return; }

    int i = 0, j = left_len, k = 0;
    while (i < left_len && j < total)
        tmp[k++] = (arr[i] <= arr[j]) ? arr[i++] : arr[j++];
    while (i < left_len)  tmp[k++] = arr[i++];
    while (j < total)     tmp[k++] = arr[j++];

    memcpy(arr, tmp, total * sizeof(int));
    free(tmp);
}

/*
 * sort_worker
 * -----------
 * Thread function for Task 2.
 * Receives a pointer to the start of its half and its length,
 * then sorts that region entirely in-place.
 * No mutex needed: the two halves are fully disjoint memory regions.
 */
static void *sort_worker(void *arg)
{
    SortArgs *a = (SortArgs *)arg;

    printf("  [SORT ] Thread #%d (tid=%lu) sorting %d elements\n",
           a->thread_index, (unsigned long)pthread_self(), a->len);

    quicksort(a->arr, 0, a->len - 1);

    printf("  [SORT ] Thread #%d done.\n", a->thread_index);
    return NULL;
}

/*
 * run_parallel_sort
 * -----------------
 * Always uses exactly 2 threads (one per half), then merges.
 */
static void run_parallel_sort(void)
{
    int half = ARRAY_SIZE / 2;

    pthread_t tids[2];
    SortArgs  args[2] = {
        { .thread_index = 0, .arr = g_data,        .len = half             },
        { .thread_index = 1, .arr = g_data + half,  .len = ARRAY_SIZE - half }
    };

    printf("\nSpawning 2 sort threads (one per half)...\n");
    double t_start = now_sec();

    for (int i = 0; i < 2; i++) {
        if (pthread_create(&tids[i], NULL, sort_worker, &args[i]) != 0) {
            perror("pthread_create");
            for (int j = 0; j < i; j++) pthread_join(tids[j], NULL);
            return;
        }
    }

    for (int i = 0; i < 2; i++)
        pthread_join(tids[i], NULL);

    printf("  Both halves sorted – merging...\n");
    merge_halves(g_data, half, ARRAY_SIZE - half);

    double elapsed = now_sec() - t_start;

    printf("\n  ✓ Parallel sort complete\n");
    printf("  Array sorted  : %s\n", is_sorted(g_data, ARRAY_SIZE) ? "YES" : "NO (BUG!)");
    printf("  Time taken    : %.4f seconds\n", elapsed);
}

/* ============================================================
   CLI MENU
   ============================================================ */
static void print_menu(void)
{
    printf("\n");
    printf("╔══════════════════════════════════════════════╗\n");
    printf("║        pthread Multithreading Demo           ║\n");
    printf("╠══════════════════════════════════════════════╣\n");
    printf("║  1. Re-generate array (1,000,000 integers)   ║\n");
    printf("║  2. Task 1 – Parallel Sum  (N threads)       ║\n");
    printf("║  3. Task 2 – Parallel Sort (2 threads)       ║\n");
    printf("║  4. Peek at first / last 10 elements         ║\n");
    printf("║  0. Exit                                     ║\n");
    printf("╚══════════════════════════════════════════════╝\n");
    printf("Choice: ");
}

static void peek_array(void)
{
    printf("\nFirst 10 elements: ");
    for (int i = 0; i < 10; i++) printf("%d ", g_data[i]);
    printf("\nLast  10 elements: ");
    for (int i = ARRAY_SIZE - 10; i < ARRAY_SIZE; i++) printf("%d ", g_data[i]);
    printf("\n");
}

/* ──────────────────────────────────────────────
   main
   ────────────────────────────────────────────── */
int main(void)
{
    printf("Initialising – filling array with %d random integers...\n", ARRAY_SIZE);
    fill_array();
    printf("Done.\n");

    int choice;
    do {
        print_menu();
        if (scanf("%d", &choice) != 1) {
            /* flush bad input */
            int c; while ((c = getchar()) != '\n' && c != EOF);
            choice = -1;
        }

        switch (choice) {
            case 1:
                printf("Re-generating array...\n");
                fill_array();
                printf("Done.\n");
                break;
            case 2:
                run_parallel_sum();
                break;
            case 3:
                run_parallel_sort();
                break;
            case 4:
                peek_array();
                break;
            case 0:
                printf("Goodbye!\n");
                break;
            default:
                printf("Unknown option. Please try again.\n");
        }
    } while (choice != 0);

    pthread_mutex_destroy(&g_sum_mutex);
    return 0;
}
