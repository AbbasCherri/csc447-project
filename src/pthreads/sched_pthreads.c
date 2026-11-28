/* Project 5 - Parallel task scheduling with Pthreads.
 *
 * Usage: sched_pthreads OUTDIR P INPUT1.ppm [INPUT2.ppm ...]     (inputs: mixed sizes)
 *   Env REPS (default 3): repetitions; the run with the best wall time per mode is shown.
 *   Env SCALE (default 50): resize each image to SCALE% of its own width, so a job's
 *   cost really scales with its image size (a fixed target width would equalise jobs).
 *
 * Job = load -> resize(SCALE%) -> brightness +10 -> gaussian -> sharpen -> save.
 * Same files, same order, same operations and same P for all three versions:
 *   sequential : one thread, jobs in order
 *   fixed      : P threads, contiguous block of jobs per thread decided up front
 *   dynamic    : P threads pull the next job index from a mutex-protected queue; the
 *                job itself runs outside the lock; each job is taken exactly once.
 * Per worker we record job count, busy time (inside jobs), queue time (lock wait + hold
 * for fetching the next job) and finish time. */

#include "ppm_io.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    const char *input;
    char output[4096];
    int status;
    int done;          /* number of times executed; must end at exactly 1 */
    int worker;
    int in_w, in_h;
    uint64_t hash;
} Job;

typedef struct {
    int id, jobs;
    double busy_ms, queue_ms, finish_ms;
} WorkerStats;

typedef struct {
    pthread_mutex_t lock;
    int next, count; /* next unclaimed job index; total jobs */
} Queue;

typedef struct {
    Job *jobs;
    int n_jobs;
    int first, last;     /* fixed mode: [first,last) */
    Queue *queue;        /* dynamic mode, else NULL */
    double start_ms;
    int scale;
    WorkerStats stats;
} Worker;

/* The unit of work. Touches only its own Job and private buffers: thread-safe. */
static void run_job(Job *j, int worker, int scale) {
    StudioImage src, out = {0};
    j->worker = worker;
    j->done++;
    if ((j->status = ppm_load(j->input, &src)))
        return;
    j->in_w = src.width;
    j->in_h = src.height;

    StudioOptions o = studio_options_default();
    o.resize_width = src.width * scale / 100 > 0 ? src.width * scale / 100 : 1;
    o.brightness = 10;
    o.filters[0] = 1;
    o.filters[1] = 2;

    j->status = studio_image_process(src.pixels, src.width, src.height, &o, 1, &out);
    if (!j->status) {
        j->hash = ppm_hash(&out);
        j->status = ppm_save(j->output, &out);
    }
    studio_image_free(&out);
    studio_image_free(&src);
}

static void *fixed_worker(void *arg) {
    Worker *w = arg;
    for (int i = w->first; i < w->last; ++i) {
        double t = studio_clock_ms();
        run_job(&w->jobs[i], w->stats.id, w->scale);
        w->stats.busy_ms += studio_clock_ms() - t;
        w->stats.jobs++;
    }
    w->stats.finish_ms = studio_clock_ms() - w->start_ms;
    return NULL;
}

static void *dynamic_worker(void *arg) {
    Worker *w = arg;
    for (;;) {
        double t0 = studio_clock_ms();
        pthread_mutex_lock(&w->queue->lock);
        int i = w->queue->next < w->queue->count ? w->queue->next++ : -1;
        pthread_mutex_unlock(&w->queue->lock);
        double t1 = studio_clock_ms();
        w->stats.queue_ms += t1 - t0;
        if (i < 0)
            break;
        run_job(&w->jobs[i], w->stats.id, w->scale); /* outside the lock */
        w->stats.busy_ms += studio_clock_ms() - t1;
        w->stats.jobs++;
    }
    w->stats.finish_ms = studio_clock_ms() - w->start_ms;
    return NULL;
}

static void set_outputs(Job *jobs, int n, const char *dir) {
    for (int i = 0; i < n; ++i) {
        snprintf(jobs[i].output, sizeof jobs[i].output, "%s/job-%03d.ppm", dir, i + 1);
        jobs[i].status = jobs[i].done = jobs[i].worker = 0;
        jobs[i].hash = 0;
    }
}

/* mode: 0 sequential, 1 fixed, 2 dynamic. Returns wall ms (thread create..join). */
static double run_mode(int mode, Job *jobs, int n, int P, int scale, Worker *ws) {
    if (mode == 0)
        P = 1;
    Queue q = {PTHREAD_MUTEX_INITIALIZER, 0, n};
    pthread_t *th = calloc((size_t)P, sizeof *th);
    double t0 = studio_clock_ms();

    for (int k = 0; k < P; ++k) {
        memset(&ws[k], 0, sizeof ws[k]);
        ws[k].stats.id = k;
        ws[k].jobs = jobs;
        ws[k].n_jobs = n;
        ws[k].first = (int)((long)k * n / P);       /* contiguous block partition */
        ws[k].last = (int)((long)(k + 1) * n / P);
        ws[k].queue = mode == 2 ? &q : NULL;
        ws[k].start_ms = t0;
        ws[k].scale = scale;
    }
    if (mode == 0) {
        fixed_worker(&ws[0]); /* sequential baseline: no thread at all */
    } else {
        for (int k = 0; k < P; ++k)
            if (pthread_create(&th[k], NULL, mode == 1 ? fixed_worker : dynamic_worker, &ws[k])) {
                fprintf(stderr, "pthread_create failed\n");
                exit(1);
            }
        for (int k = 0; k < P; ++k)
            pthread_join(th[k], NULL);
    }
    double wall = studio_clock_ms() - t0;
    pthread_mutex_destroy(&q.lock);
    free(th);
    return wall;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: sched_pthreads OUTDIR P INPUT1.ppm [INPUT2.ppm ...]\n");
        return 1;
    }
    const char *outdir = argv[1];
    int P = atoi(argv[2]), n = argc - 3;
    if (P < 1 || P > 256) {
        fprintf(stderr, "P must be in 1..256\n");
        return 1;
    }
    int reps = getenv("REPS") ? atoi(getenv("REPS")) : 3;
    int scale = getenv("SCALE") ? atoi(getenv("SCALE")) : 50;
    if (reps < 1)
        reps = 1;
    if (scale < 1 || scale > 400)
        scale = 50;

    static const char *names[3] = {"sequential", "fixed", "dynamic"};
    char dirs[3][4096];
    mkdir(outdir, 0777);
    for (int m = 0; m < 3; ++m) {
        snprintf(dirs[m], sizeof dirs[m], "%s/%s", outdir, names[m]);
        mkdir(dirs[m], 0777);
    }

    Job *jobs[3];
    Worker *ws[3], *best_ws[3];
    double best[3];
    for (int m = 0; m < 3; ++m) {
        jobs[m] = calloc((size_t)n, sizeof(Job));
        for (int i = 0; i < n; ++i)
            jobs[m][i].input = argv[3 + i];
        ws[m] = calloc((size_t)P, sizeof(Worker));
        best_ws[m] = calloc((size_t)P, sizeof(Worker));
        best[m] = 1e300;
    }

    int bad = 0;
    for (int r = 0; r < reps; ++r)
        for (int m = 0; m < 3; ++m) {
            set_outputs(jobs[m], n, dirs[m]);
            double wall = run_mode(m, jobs[m], n, P, scale, ws[m]);
            for (int i = 0; i < n; ++i)
                if (jobs[m][i].done != 1 || jobs[m][i].status) {
                    fprintf(stderr, "%s: job %d done=%d status=%d\n", names[m], i + 1,
                            jobs[m][i].done, jobs[m][i].status);
                    ++bad;
                }
            if (wall < best[m]) {
                best[m] = wall;
                memcpy(best_ws[m], ws[m], (size_t)(m ? P : 1) * sizeof(Worker));
            }
        }

    for (int m = 1; m < 3; ++m)
        for (int i = 0; i < n; ++i)
            if (jobs[m][i].hash != jobs[0][i].hash)
                ++bad;

    printf("jobs=%d P=%d scale=%d%% reps=%d (best wall time per mode)\n", n, P, scale, reps);
    for (int m = 0; m < 3; ++m) {
        int workers = m ? P : 1;
        printf("\n%-10s wall %9.1f ms  speedup %5.2fx\n", names[m], best[m], best[0] / best[m]);
        double sum = 0, max = 0;
        for (int k = 0; k < workers; ++k) {
            WorkerStats *s = &best_ws[m][k].stats;
            printf("  worker %2d: jobs %3d  busy %9.1f ms  queue %7.3f ms  finish %9.1f ms  idle %8.1f ms\n",
                   s->id, s->jobs, s->busy_ms, s->queue_ms, s->finish_ms, best[m] - s->busy_ms);
            sum += s->busy_ms;
            if (s->busy_ms > max)
                max = s->busy_ms;
        }
        if (m)
            printf("  load imbalance (max busy / mean busy) = %.3f\n", max / (sum / workers));
    }
    printf("\ncheck: %s\n", bad ? "FAILED (missing/duplicate job, error or output mismatch)"
                               : "every job ran exactly once; all outputs identical to sequential");
    return bad ? 2 : 0;
}
