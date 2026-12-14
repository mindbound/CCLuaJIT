/*
** machine_test.c: Tier 0 of S1, S2 and S6a, the native machine core (natives/src/machine.c) without a JVM
** (docs/port-1.21.1/M1.md section 3.15, items 1-10, and the "try to break" list of section 3.17; S2 events:
** docs/port-1.21.1/S2.md section 6.1, items 4, 11 and 12; S6a aborts: docs/port-1.21.1/S6a.md section 6.1,
** items 13 and 14, which read the bios files of docs/port-1.21.1/artifacts/s6a/bios/).
**
** natives/tests/machine-test.sh builds it together with machine.c compiled with -DCCLJ_TEST, against an assert and
** API-check build of the patched LuaJIT, and runs it. The host functions talk to machine.c through wire format v1
** with their own small codec below, written from the format description, so machine.c's encoder and decoders are
** also checked against an independent implementation.
**
** usage: machine_test [--smoke]
**   --smoke  one machine end to end only: machine-test.sh uses it to see whether a sanitized build runs at all.
** Prints one line per check ("ok   <name>" or "FAIL <name>: <detail>") and a summary. Exit 0: every check passed;
** 1: a check failed.
*/
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#else
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#endif

#include "lua.h"
#include "lauxlib.h"
/* Internal: only to read the JIT flags and maxmcode of a loaded machine (test 1). The xcflags of the LuaJIT
** tree are on the command line, so these structures have the library's layout.
*/
#include "lj_obj.h"
#include "lj_jit.h"
#include "lj_dispatch.h"

#include "cclj_machine.h"

#define KEY   UINT64_C(0x9e3779b97f4a7c15)
#define LIMIT ((size_t)64 << 20)   /* the production cap */
#define MEM_GROWTH_MAX ((size_t)16 << 20)   /* test 10: process memory growth allowed over 1,000 machines */

/* The G1 bios (M1.md section 3.1) and its machine error (section 3.15 item 5). */
static const char G1_BIOS[] = "term.write(\"hi\")\nlocal x = 1\nerror(\"boom\")";
static const char G1_MSG[] =
  "bios.lua:3: boom\nstack traceback:\n\t[C]: in function 'error'\n\tbios.lua:3: in main chunk";

/* -- Report ------------------------------------------------------------------ */

static int n_checks, n_failed;   /* main thread only */

/* Printable form of n bytes (\n, \t, \\, \xNN), cut with "..." to fit cap. */
static const char *esc(const void *p, size_t n, char *out, size_t cap)
{
  static const char hex[] = "0123456789abcdef";
  const unsigned char *s = (const unsigned char *)p;
  size_t i, k = 0;
  for (i = 0; i < n && k + 8 < cap; i++) {
    unsigned c = s[i];
    if (c == '\n') { out[k++] = '\\'; out[k++] = 'n'; }
    else if (c == '\t') { out[k++] = '\\'; out[k++] = 't'; }
    else if (c == '\\') { out[k++] = '\\'; out[k++] = '\\'; }
    else if (c >= 0x20 && c < 0x7f) out[k++] = (char)c;
    else { out[k++] = '\\'; out[k++] = 'x'; out[k++] = hex[c >> 4]; out[k++] = hex[c & 15]; }
  }
  if (i < n) { out[k++] = '.'; out[k++] = '.'; out[k++] = '.'; }
  out[k] = '\0';
  return out;
}

static void check(int pass, const char *name, const char *fmt, ...)
{
  char d[1600] = "";
  if (fmt != NULL) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d, sizeof(d), fmt, ap);
    va_end(ap);
  }
  n_checks++;
  if (!pass) n_failed++;
  printf("%s %s%s%s\n", pass ? "ok  " : "FAIL", name, d[0] ? ": " : "", d);
  fflush(stdout);
}

static void *xmalloc(size_t n)
{
  void *p = malloc(n ? n : 1);
  if (p == NULL) { fputs("machine_test: out of memory\n", stderr); exit(3); }
  return p;
}

/* -- Threads and time ---------------------------------------------------------- */

typedef struct thr_box { void (*fn)(void *); void *arg; } thr_box;

#ifdef _WIN32
typedef HANDLE thr_t;
static DWORD WINAPI thr_main(LPVOID p) { thr_box *b = (thr_box *)p; b->fn(b->arg); return 0; }
static int thr_start(thr_t *t, thr_box *b) { *t = CreateThread(NULL, 0, thr_main, b, 0, NULL); return *t != NULL; }
static void thr_join(thr_t t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
static void thr_yield(void) { Sleep(0); }
static double now_s(void) { return (double)GetTickCount64() / 1000.0; }
/* A monotonic clock in milliseconds, with the resolution that S6a's request timing needs. */
static double now_ms(void)
{
  LARGE_INTEGER f, c;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}
/* The process's private bytes (committed memory), or -1. */
static double mem_bytes(void)
{
  PROCESS_MEMORY_COUNTERS_EX pmc;
  memset(&pmc, 0, sizeof(pmc));
  if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc))) return -1;
  return (double)pmc.PrivateUsage;
}
#else
typedef pthread_t thr_t;
static void *thr_main(void *p) { thr_box *b = (thr_box *)p; b->fn(b->arg); return NULL; }
static int thr_start(thr_t *t, thr_box *b) { return pthread_create(t, NULL, thr_main, b) == 0; }
static void thr_join(thr_t t) { pthread_join(t, NULL); }
static void sleep_ms(int ms)
{
  struct timespec ts;
  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (long)(ms % 1000) * 1000000L;
  while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {}
}
static void thr_yield(void) { sched_yield(); }
static double now_s(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
static double now_ms(void) { return now_s() * 1000.0; }
/* The process's resident bytes, or -1. */
static double mem_bytes(void)
{
  FILE *f = fopen("/proc/self/statm", "r");
  unsigned long size, resident;
  int n;
  if (f == NULL) return -1;
  n = fscanf(f, "%lu %lu", &size, &resident);
  fclose(f);
  return n == 2 ? (double)resident * (double)sysconf(_SC_PAGESIZE) : -1;
}
#endif

/* Waits until now_ms() reaches t, sleeping while more than 20 ms remain (Windows sleeps in 15.6 ms steps) and
** yielding after that. 0 if *stop (read with __atomic; may be NULL) was set first.
*/
static int wait_until(double t, const int *stop)
{
  double d;
  while ((d = t - now_ms()) > 0) {
    if (stop != NULL && __atomic_load_n(stop, __ATOMIC_SEQ_CST)) return 0;
    if (d > 20) sleep_ms(1); else thr_yield();
  }
  return 1;
}

/* Runs fn(arg) on a new thread and waits for it. */
static int on_thread(void (*fn)(void *), void *arg)
{
  thr_box b;
  thr_t t;
  b.fn = fn; b.arg = arg;
  if (!thr_start(&t, &b)) return 0;
  thr_join(t);
  return 1;
}

/* -- Random numbers (xorshift64*, fixed seeds: every run is the same) --------- */

static uint64_t rnd(uint64_t *s)
{
  uint64_t x = *s;
  x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
  *s = x;
  return x * UINT64_C(0x2545f4914f6cdd1d);
}

/* -- Byte buffers (cm_buf, grown with realloc as the machine expects) ---------- */

static void cb_need(cm_buf *b, size_t k)
{
  if (b->len + k > b->cap) {
    size_t c = b->cap ? b->cap : 64;
    while (c < b->len + k) c *= 2;
    b->data = (unsigned char *)realloc(b->data, c);
    if (b->data == NULL) { fputs("machine_test: out of memory\n", stderr); exit(3); }
    b->cap = c;
  }
}
static void cb_u8(cm_buf *b, unsigned v) { cb_need(b, 1); b->data[b->len++] = (unsigned char)v; }
static void cb_u32(cm_buf *b, uint32_t v)
{
  int i;
  cb_need(b, 4);
  for (i = 0; i < 4; i++) b->data[b->len++] = (unsigned char)(v >> (8 * i));
}
static void cb_f64(cm_buf *b, double d)
{
  uint64_t u;
  int i;
  memcpy(&u, &d, 8);
  cb_need(b, 8);
  for (i = 0; i < 8; i++) b->data[b->len++] = (unsigned char)(u >> (8 * i));
}
static void cb_mem(cm_buf *b, const void *p, size_t n)
{
  cb_need(b, n);
  if (n > 0) memcpy(b->data + b->len, p, n);
  b->len += n;
}
static void cb_str(cm_buf *b, const void *p, size_t n) { cb_u32(b, (uint32_t)n); cb_mem(b, p, n); }
static void cb_strz(cm_buf *b, const char *s) { cb_str(b, s, strlen(s)); }
static void cb_cat(cm_buf *b, const char *s) { cb_mem(b, s, strlen(s)); }
static void cb_free(cm_buf *b) { free(b->data); b->data = NULL; b->len = b->cap = 0; }

/* -- The test's own wire codec --------------------------------------------------- */

typedef struct tval {
  unsigned tag;                /* 0 nil, 1 false, 2 true, 3 number, 4 string */
  double num;
  const unsigned char *s;      /* points into the buffer that was read */
  size_t len;
} tval;

static uint32_t get_u32(const unsigned char *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int32_t as_i32(uint32_t u)
{
  int32_t v;
  memcpy(&v, &u, 4);
  return v;
}

/* Reads one value; 0 if it is malformed. */
static int tv_read(const unsigned char **p, size_t *left, tval *v)
{
  uint32_t n;
  if (*left < 1) return 0;
  v->tag = **p;
  (*p)++; (*left)--;
  switch (v->tag) {
  case 0: case 1: case 2:
    return 1;
  case 3: {
    uint64_t u = 0;
    int i;
    if (*left < 8) return 0;
    for (i = 7; i >= 0; i--) u = (u << 8) | (*p)[i];
    memcpy(&v->num, &u, 8);
    *p += 8; *left -= 8;
    return 1;
  }
  case 4:
    if (*left < 4) return 0;
    n = get_u32(*p);
    *p += 4; *left -= 4;
    if (n > *left) return 0;
    v->s = *p; v->len = n;
    *p += n; *left -= n;
    return 1;
  default:
    return 0;
  }
}

static void tv_write(cm_buf *b, const tval *v)
{
  cb_u8(b, v->tag);
  if (v->tag == 3) cb_f64(b, v->num);
  else if (v->tag == 4) cb_str(b, v->s, v->len);
}

/* Equal as Lua sees them after a round trip: NaN equals NaN (Lua canonicalizes NaNs), -0 differs from 0. */
static int tv_equal(const tval *a, const tval *b)
{
  if (a->tag != b->tag) return 0;
  if (a->tag == 3) {
    uint64_t x, y;
    if (a->num != a->num) return b->num != b->num;
    memcpy(&x, &a->num, 8); memcpy(&y, &b->num, 8);
    return x == y;
  }
  if (a->tag == 4) return a->len == b->len && (a->len == 0 || memcmp(a->s, b->s, a->len) == 0);
  return 1;
}

static int tv_is_str(const tval *v, const char *s)
{
  size_t n = strlen(s);
  return v->tag == 4 && v->len == n && memcmp(v->s, s, n) == 0;
}

static tval tv_num(double d) { tval v; memset(&v, 0, sizeof(v)); v.tag = 3; v.num = d; return v; }
static tval tv_str(const void *s, size_t n)
{
  tval v;
  memset(&v, 0, sizeof(v));
  v.tag = 4; v.s = (const unsigned char *)s; v.len = n;
  return v;
}
static tval tv_bool(int b) { tval v; memset(&v, 0, sizeof(v)); v.tag = b ? 2 : 1; return v; }

static void reply_values(cm_buf *rep, const tval *v, int n)
{
  int i;
  cb_u8(rep, 0);
  cb_u32(rep, (uint32_t)n);
  for (i = 0; i < n; i++) tv_write(rep, &v[i]);
}
static void reply_none(cm_buf *rep) { reply_values(rep, NULL, 0); }
static void reply_one(cm_buf *rep, tval v) { reply_values(rep, &v, 1); }
/* An ERROR record; msg NULL is a nil message. */
static void reply_error(cm_buf *rep, int32_t level, const void *msg, size_t len)
{
  uint32_t u;
  memcpy(&u, &level, 4);
  cb_u8(rep, 1);
  cb_u32(rep, u);
  if (msg != NULL) { cb_u8(rep, 4); cb_str(rep, msg, len); }
  else cb_u8(rep, 0);
}

/* Reference reply decoder: the oracle of the reply fuzz. kind -1: invalid; 0: VALUES; 1: ERROR. */
#define REF_MAXV 4096
typedef struct refreply {
  int kind;
  uint32_t n;
  tval v[REF_MAXV];
  int32_t level;
  tval msg;
} refreply;

static void ref_reply(const unsigned char *d, size_t len, refreply *r)
{
  const unsigned char *p = d;
  size_t left = len;
  unsigned kind;
  uint32_t i;
  r->kind = -1;
  if (left < 1) return;
  kind = *p++; left--;
  if (kind == 0) {
    if (left < 4) return;
    r->n = get_u32(p); p += 4; left -= 4;
    if (r->n > left || r->n > REF_MAXV) return;   /* REF_MAXV is above anything the generators make */
    for (i = 0; i < r->n; i++)
      if (!tv_read(&p, &left, &r->v[i])) return;
    if (left != 0) return;
    r->kind = 0;
  } else if (kind == 1) {
    if (left < 4) return;
    r->level = as_i32(get_u32(p)); p += 4; left -= 4;
    if (!tv_read(&p, &left, &r->msg) || (r->msg.tag != 0 && r->msg.tag != 4) || left != 0) return;
    r->kind = 1;
  }
}

/* Reference spec checker: the oracle of the spec fuzz. 1 = valid; *nfn methods; up to maxnames API names. */
typedef struct refname { const unsigned char *s; size_t len; } refname;

static int ref_str(const unsigned char **p, size_t *left, const unsigned char **s, size_t *len)
{
  uint32_t n;
  if (*left < 4) return 0;
  n = get_u32(*p);
  *p += 4; *left -= 4;
  if (n > 256 || n > *left) return 0;
  *s = *p; *len = n;
  *p += n; *left -= n;
  return 1;
}

static int ref_spec(const unsigned char *d, size_t len, uint32_t *nfn, refname *names, int maxnames, int *nnames)
{
  const unsigned char *p = d, *s;
  size_t left = len, sl;
  uint32_t napi, a, k, nn, nm;
  uint64_t total = 0;
  *nnames = 0;
  if (left < 4) return 0;
  napi = get_u32(p); p += 4; left -= 4;
  for (a = 0; a < napi; a++) {
    if (left < 4) return 0;
    nn = get_u32(p); p += 4; left -= 4;
    for (k = 0; k < nn; k++) {
      if (!ref_str(&p, &left, &s, &sl)) return 0;
      if (*nnames < maxnames) { names[*nnames].s = s; names[*nnames].len = sl; (*nnames)++; }
    }
    if (left < 1 || *p > 1) return 0;
    if (*p++ == 1) { left--; if (!ref_str(&p, &left, &s, &sl)) return 0; }
    else left--;
    if (left < 4) return 0;
    nm = get_u32(p); p += 4; left -= 4;
    total += nm;
    if (total > 65536) return 0;
    for (k = 0; k < nm; k++) {
      if (!ref_str(&p, &left, &s, &sl)) return 0;
      if (left < 1 || (*p & ~1u) != 0) return 0;
      p++; left--;
    }
  }
  if (left != 0) return 0;
  *nfn = (uint32_t)total;
  return 1;
}

/* -- Host ---------------------------------------------------------------------- */

typedef struct fuzz fuzz;
typedef struct host host;
typedef int (*hfn)(host *h, cm_buf *rep);

struct host {
  cm_machine *m;
  tval *args;                       /* the decoded request, valid during the call */
  int nargs, args_cap;
  uint32_t fn;
  long calls, bad_req;              /* bad_req: malformed requests, or a reply buffer not empty on entry */
  unsigned char req[64];            /* the last request, if it was this short */
  size_t req_len;
  size_t req_max;
  char log[512];                    /* term.write output */
  size_t loglen;
  int marks;
  const unsigned char *raw;         /* t.raw() replies with these bytes (or from fz) */
  size_t rawlen;
  fuzz *fz;
  int re_resume, re_load, re_free;  /* t.reenter() */
  unsigned char re_msg[64];
  size_t re_msglen;
  int gate, blocked;                /* __atomic: t.block() sets blocked, then waits for gate */
  int re_event;                     /* t.reenter(): cm_resume with an event (S2) */
  const cm_buf *cur_req;            /* the request of the host call in progress */
  cm_buf took;                      /* t.take(): a copy of its whole request */
  long takes;                       /* t.take() calls */
  /* S6a (S6a.md section 6.1). The requester thread reads ngate (__atomic) and then gate_t; the rest is written and
  ** read on the owner thread only. marks is __atomic too.
  */
  int marks_ab;                     /* t.mark() calls made while cm_test_abort reports aborting 1 */
  int ngate;                        /* t.gate() calls in this run */
  double gate_t[16];                /* now_ms() of t.gate() call k (1..15) */
  long gate_hooks;                  /* the hook count at the first t.gate() of the run, -1 before it */
  long gate_calls;                  /* host calls up to and with the first t.gate() */
  long reqs;                        /* t.req() calls */
  double hard_t;                    /* now_ms() when t.req or t.closeme first sent HARD or CLOSE, 0 if not */
  char replog[600];                 /* t.report(): one line per call, joined by " / " */
};

static void host_init(host *h) { memset(h, 0, sizeof(*h)); }
static void host_done(host *h) { free(h->args); h->args = NULL; h->args_cap = 0; cb_free(&h->took); }

static hfn g_fns[32];
static int g_nfn;
static cm_buf g_spec;

static int host_call(void *hp, uint32_t fn, const cm_buf *req, cm_buf *rep)
{
  host *h = (host *)hp;
  const unsigned char *p = req->data;
  size_t left = req->len;
  uint32_t n, i;
  h->calls++;
  h->cur_req = req;
  if (rep->len != 0) h->bad_req++;
  if (req->len > h->req_max) h->req_max = req->len;
  h->req_len = req->len;
  if (req->len <= sizeof(h->req)) memcpy(h->req, req->data, req->len);
  if (left < 4) { h->bad_req++; return CM_HOST_E_JAVA; }
  n = get_u32(p); p += 4; left -= 4;
  if (n > left) { h->bad_req++; return CM_HOST_E_JAVA; }
  if ((int)n > h->args_cap) {
    free(h->args);
    h->args_cap = (int)n + 16;
    h->args = (tval *)xmalloc(sizeof(tval) * (size_t)h->args_cap);
  }
  for (i = 0; i < n; i++)
    if (!tv_read(&p, &left, &h->args[i])) { h->bad_req++; return CM_HOST_E_JAVA; }
  if (left != 0) { h->bad_req++; return CM_HOST_E_JAVA; }
  h->nargs = (int)n;
  h->fn = fn;
  if (fn >= (uint32_t)g_nfn) { h->bad_req++; return CM_HOST_E_JAVA; }
  return g_fns[fn](h, rep);
}

static double arg_num(host *h, int i) { return i < h->nargs && h->args[i].tag == 3 ? h->args[i].num : 0; }

static int fuzz_serve(fuzz *fz, cm_buf *rep);
static int fuzz_check(fuzz *fz, host *h, cm_buf *rep);

/* t.echo(...): returns its arguments. */
static int h_echo(host *h, cm_buf *rep) { reply_values(rep, h->args, h->nargs); return CM_HOST_OK; }

/* t.err(level, msg): an ERROR record; a missing or non-string msg is nil. */
static int h_err(host *h, cm_buf *rep)
{
  int32_t level = (int32_t)arg_num(h, 0);
  if (h->nargs > 1 && h->args[1].tag == 4) reply_error(rep, level, h->args[1].s, h->args[1].len);
  else reply_error(rep, level, NULL, 0);
  return CM_HOST_OK;
}

/* t.raw(): replies with h->raw, or with the next fuzz case. */
static int h_raw(host *h, cm_buf *rep)
{
  if (h->fz != NULL) return fuzz_serve(h->fz, rep);
  cb_mem(rep, h->raw, h->rawlen);
  return CM_HOST_OK;
}

/* t.check(...): the fuzz oracle. */
static int h_check(host *h, cm_buf *rep) { return h->fz ? fuzz_check(h->fz, h, rep) : CM_HOST_E_JAVA; }

/* t.code(c): returns c as the host status, without a reply. */
static int h_code(host *h, cm_buf *rep) { (void)rep; return (int)arg_num(h, 0); }

/* t.reenter(): calls cm_resume (without and with an event), cm_load and cm_free on its own machine from inside the
** host call.
*/
static int h_reenter(host *h, cm_buf *rep)
{
  static const unsigned char ev[] = {1, 0, 0, 0, 4, 1, 0, 0, 0, 'e'};   /* the event "e" */
  size_t len;
  const unsigned char *msg;
  tval v[4];
  h->re_resume = cm_resume(h->m, host_call, h, NULL, 0);
  h->re_event = cm_resume(h->m, host_call, h, ev, sizeof(ev));
  h->re_load = cm_load(h->m, g_spec.data, g_spec.len, (const unsigned char *)"", 0);
  h->re_free = cm_free(h->m);
  /* White box: the header does not let a caller read the message after CM_ST_BUSY. Here it is race-free (the
  ** owner's own thread, and nothing writes the message during a host call), and it shows that the three refused
  ** calls wrote nothing.
  */
  msg = cm_message(h->m, &len, NULL);
  if (len > sizeof(h->re_msg)) len = sizeof(h->re_msg);
  memcpy(h->re_msg, msg, len);
  h->re_msglen = len;
  v[0] = tv_num(h->re_resume);
  v[1] = tv_str(h->re_msg, h->re_msglen);
  v[2] = tv_num(h->re_load);
  v[3] = tv_num(h->re_free);
  reply_values(rep, v, 4);
  return CM_HOST_OK;
}

/* t.mark(): counts its calls, and those made while the machine has begun a hard abort (S6a 13d: none may run). */
static int h_mark(host *h, cm_buf *rep)
{
  int ab = 0, sd;
  uint32_t rq;
  long hk;
  if (h->m != NULL) cm_test_abort(h->m, &ab, &sd, &rq, &hk);
  __atomic_add_fetch(&h->marks, 1, __ATOMIC_SEQ_CST);
  if (ab) h->marks_ab++;
  reply_none(rep);
  return CM_HOST_OK;
}
static int h_nop(host *h, cm_buf *rep) { (void)h; reply_none(rep); return CM_HOST_OK; }
static int h_f(host *h, cm_buf *rep) { (void)h; reply_error(rep, 1, "f failed", 8); return CM_HOST_OK; }

/* t.block(): waits (up to 20 s) until another thread opens the gate. */
static int h_block(host *h, cm_buf *rep)
{
  double t0 = now_s();
  __atomic_store_n(&h->blocked, 1, __ATOMIC_SEQ_CST);
  while (!__atomic_load_n(&h->gate, __ATOMIC_SEQ_CST) && now_s() - t0 < 20) sleep_ms(1);
  reply_none(rep);
  return CM_HOST_OK;
}

/* t.argc(...): the wire tags of its arguments as a string, e.g. "0 2 4". */
static int h_argc(host *h, cm_buf *rep)
{
  char s[256];
  size_t k = 0;
  int i;
  for (i = 0; i < h->nargs && k + 3 < sizeof(s); i++) {
    if (i) s[k++] = ' ';
    s[k++] = (char)('0' + h->args[i].tag);
  }
  reply_one(rep, tv_str(s, k));
  return CM_HOST_OK;
}

/* LuaJIT's own count of its heap: what the cap must count too (M1.md section 3.7, cm_new step 5). */
static double gc_bytes(cm_machine *m)
{
  lua_State *L = (lua_State *)cm_test_state(m);
  return (double)lua_gc(L, LUA_GCCOUNT, 0) * 1024.0 + (double)lua_gc(L, LUA_GCCOUNTB, 0);
}

/* t.used(): the cap's count minus LuaJIT's own count, in the middle of a run (0 when the accounting is right). */
static int h_used(host *h, cm_buf *rep)
{
  reply_one(rep, tv_num((double)cm_test_used(h->m) - gc_bytes(h->m)));
  return CM_HOST_OK;
}

/* t.capnow([n]): lowers the cap to the bytes in use plus n (default 0), so the next Lua allocation fails. */
static int h_capnow(host *h, cm_buf *rep)
{
  cm_test_limit(h->m, cm_test_used(h->m) + (size_t)arg_num(h, 0));
  reply_none(rep);
  return CM_HOST_OK;
}

/* t.gate(): counts its calls and records when each came; the first call of a run also records the hook count and
** the host calls so far. The requester thread waits for it (S6a.md section 6.1).
*/
static int h_gate(host *h, cm_buf *rep)
{
  int k = h->ngate + 1, ab, sd;
  uint32_t rq;
  if (k == 1) {
    cm_test_abort(h->m, &ab, &sd, &rq, &h->gate_hooks);
    h->gate_calls = h->calls;
  }
  if (k < (int)(sizeof(h->gate_t) / sizeof(h->gate_t[0]))) h->gate_t[k] = now_ms();
  __atomic_store_n(&h->ngate, k, __ATOMIC_SEQ_CST);
  reply_none(rep);
  return CM_HOST_OK;
}

/* t.req(bits) and t.closeme(): cm_request from phase 2; they return nothing. */
static int host_request(host *h, uint32_t bits, cm_buf *rep)
{
  if ((bits & (CM_RQ_HARD | CM_RQ_CLOSE)) != 0 && h->hard_t == 0) h->hard_t = now_ms();
  cm_request(h->m, bits);
  reply_none(rep);
  return CM_HOST_OK;
}
static int h_req(host *h, cm_buf *rep) { h->reqs++; return host_request(h, (uint32_t)arg_num(h, 0), rep); }
static int h_closeme(host *h, cm_buf *rep) { return host_request(h, CM_RQ_CLOSE, rep); }

/* Appends to replog; what does not fit is cut. */
static void rep_put(host *h, const char *fmt, ...)
{
  size_t k = strlen(h->replog);
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(h->replog + k, sizeof(h->replog) - k, fmt, ap);
  va_end(ap);
}

/* t.report(...): appends its arguments (numbers with %.14g) as one line to replog. */
static int h_report(host *h, cm_buf *rep)
{
  int i;
  if (h->replog[0] != '\0') rep_put(h, " / ");
  for (i = 0; i < h->nargs; i++) {
    const tval *v = &h->args[i];
    const char *sep = i ? " " : "";
    if (v->tag == 3) rep_put(h, "%s%.14g", sep, v->num);
    else if (v->tag == 4) rep_put(h, "%s%.*s", sep, (int)v->len, (const char *)v->s);
    else rep_put(h, "%s%s", sep, v->tag == 0 ? "nil" : v->tag == 1 ? "false" : "true");
  }
  reply_none(rep);
  return CM_HOST_OK;
}

/* t.ws(): " ", a load reader that never ends a chunk (S6a 13p). t.now(): now_ms(). */
static int h_ws(host *h, cm_buf *rep) { (void)h; reply_one(rep, tv_str(" ", 1)); return CM_HOST_OK; }
static int h_now(host *h, cm_buf *rep) { (void)h; reply_one(rep, tv_num(now_ms())); return CM_HOST_OK; }

/* term.write(s): appends s to the log. */
static int h_write(host *h, cm_buf *rep)
{
  if (h->nargs > 0 && h->args[0].tag == 4) {
    size_t n = h->args[0].len;
    if (n > sizeof(h->log) - 1 - h->loglen) n = sizeof(h->log) - 1 - h->loglen;
    memcpy(h->log + h->loglen, h->args[0].s, n);
    h->loglen += n;
    h->log[h->loglen] = '\0';
  }
  reply_none(rep);
  return CM_HOST_OK;
}

/* t.take(...): keeps a copy of its whole request (the count and the values) in h->took. */
static int h_take(host *h, cm_buf *rep)
{
  h->took.len = 0;
  cb_mem(&h->took, h->cur_req->data, h->cur_req->len);
  h->takes++;
  reply_none(rep);
  return CM_HOST_OK;
}

/* alias1.which(): its own function index. */
static int h_which(host *h, cm_buf *rep) { reply_one(rep, tv_num(h->fn)); return CM_HOST_OK; }

/* The default spec: 4 APIs, 23 host functions. */
typedef struct mdef { const char *name; unsigned flags; hfn fn; } mdef;

static const mdef T_METHODS[] = {
  {"echo", 0, h_echo}, {"err", 0, h_err}, {"raw", 0, h_raw}, {"check", 0, h_check}, {"code", 0, h_code},
  {"reenter", 0, h_reenter}, {"mark", 0, h_mark}, {"nop", 0, h_nop}, {"f", 0, h_f}, {"block", 0, h_block},
  {"argc", 0, h_argc}, {"used", 0, h_used}, {"capnow", 0, h_capnow}, {"take", 0, h_take},
  {"gate", 0, h_gate}, {"req", 0, h_req}, {"closeme", 0, h_closeme}, {"report", 0, h_report}, {"ws", 0, h_ws},
  {"now", 0, h_now}
};
static const mdef TERM_METHODS[] = {{"write", 0, h_write}};
static const mdef ALIAS_METHODS[] = {{"which", CM_WIRE_MAY_YIELD, h_which}, {"which2", 0, h_which}};
#define N_T     ((int)(sizeof(T_METHODS) / sizeof(T_METHODS[0])))
#define FN_WRITE N_T
#define FN_WHICH (N_T + 1)

static void spec_api(cm_buf *b, int nnames, const char *n1, const char *n2, const char *module,
                     const mdef *ms, int nm)
{
  int i;
  cb_u32(b, (uint32_t)nnames);
  cb_strz(b, n1);
  if (nnames > 1) cb_strz(b, n2);
  if (module) { cb_u8(b, 1); cb_strz(b, module); } else cb_u8(b, 0);
  cb_u32(b, (uint32_t)nm);
  for (i = 0; i < nm; i++) {
    cb_strz(b, ms[i].name);
    cb_u8(b, ms[i].flags);
    g_fns[g_nfn++] = ms[i].fn;
  }
}

static void build_spec(void)
{
  g_nfn = 0;
  cb_u32(&g_spec, 4);
  spec_api(&g_spec, 1, "t", NULL, "t", T_METHODS, N_T);
  spec_api(&g_spec, 1, "term", NULL, NULL, TERM_METHODS, 1);
  spec_api(&g_spec, 2, "alias1", "alias2", "aliasmod", ALIAS_METHODS, 2);
  spec_api(&g_spec, 1, "empty", NULL, "emptymod", NULL, 0);
}

/* -- Running a machine ----------------------------------------------------------- */

typedef struct outcome {
  int load_st, st, free_st;   /* -1: not called */
  unsigned char *msg;         /* copy of cm_message after the last call, NUL-terminated */
  size_t len, tb;
  int cotop_b, cotop_a;
} outcome;

static long g_cotop_errors, g_cotop_runs;   /* lua_gettop(co) changed by append_traceback */
static long g_tb_leaks;                     /* tracebacks with "0x" or "[builtin" in them */
static long g_tb_badline;                   /* tracebacks with a line number of 0 or below (":-", ":0: in") */

static void out_init(outcome *o) { memset(o, 0, sizeof(*o)); o->load_st = o->st = o->free_st = -1; o->tb = SIZE_MAX; }
static void out_free(outcome *o) { free(o->msg); o->msg = NULL; }

static void out_msg(outcome *o, const cm_machine *m)
{
  const unsigned char *p = cm_message(m, &o->len, &o->tb);
  free(o->msg);
  o->msg = (unsigned char *)xmalloc(o->len + 1);
  memcpy(o->msg, p, o->len);
  o->msg[o->len] = '\0';
}

static void note_cotop(outcome *o, const cm_machine *m)
{
  cm_test_cotop(m, &o->cotop_b, &o->cotop_a);
  if (o->st == CM_ST_ERROR && o->tb != SIZE_MAX) {   /* also called on the churn threads */
    size_t i;
    __atomic_add_fetch(&g_cotop_runs, 1, __ATOMIC_SEQ_CST);
    if (o->cotop_b != o->cotop_a) __atomic_add_fetch(&g_cotop_errors, 1, __ATOMIC_SEQ_CST);
    for (i = o->tb; i + 2 <= o->len; i++) {
      if ((o->msg[i] == '0' && o->msg[i + 1] == 'x') ||
          (i + 8 <= o->len && memcmp(o->msg + i, "[builtin", 8) == 0)) {
        __atomic_add_fetch(&g_tb_leaks, 1, __ATOMIC_SEQ_CST);
        break;
      }
    }
    /* A Lua frame without a line leaves "<line>:" out (M1.md section 3.7), so no frame shows line 0 or -1. */
    for (i = o->tb; i + 2 <= o->len; i++) {
      if ((o->msg[i] == ':' && o->msg[i + 1] == '-') ||
          (i + 6 <= o->len && memcmp(o->msg + i, ":0: in", 6) == 0)) {
        __atomic_add_fetch(&g_tb_badline, 1, __ATOMIC_SEQ_CST);
        break;
      }
    }
  }
}

/* Cap accounting: the cap counts exactly the bytes that LuaJIT counts (M1.md section 3.7: cm_new starts from
** LUA_GCCOUNT and LUA_GCCOUNTB; cm_alloc counts every growth, shrink and free). Checked between calls.
*/
static long g_acct_checks, g_acct_bad;   /* __atomic */
static int g_acct_first_set;
static char g_acct_first[200];

static void acct_note(cm_machine *m, const char *when)
{
  double used = (double)cm_test_used(m), gc = gc_bytes(m);
  int zero = 0;
  __atomic_add_fetch(&g_acct_checks, 1, __ATOMIC_SEQ_CST);
  if (used == gc) return;
  __atomic_add_fetch(&g_acct_bad, 1, __ATOMIC_SEQ_CST);
  if (__atomic_compare_exchange_n(&g_acct_first_set, &zero, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    snprintf(g_acct_first, sizeof(g_acct_first), "%s: the cap counts %.0f bytes, LuaJIT %.0f", when, used, gc);
}

/* cm_load with the default spec and a NUL-terminated bios. */
static int load_z(cm_machine *m, const char *bios)
{
  return cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)bios, strlen(bios));
}

/* New machine, load the default spec and bios, resume once, free. */
static void run_len(host *h, size_t limit, const char *bios, size_t blen, outcome *o)
{
  cm_machine *m = cm_new(limit, KEY);
  out_init(o);
  if (m == NULL) return;
  h->m = m;
  o->load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)bios, blen);
  out_msg(o, m);
  acct_note(m, "after cm_load");
  if (o->load_st == CM_ST_OK) {
    o->st = cm_resume(m, host_call, h, NULL, 0);
    out_msg(o, m);
    note_cotop(o, m);
    acct_note(m, "after cm_resume");
  }
  o->free_st = cm_free(m);
  h->m = NULL;
}
static void run(host *h, const char *bios, outcome *o) { run_len(h, LIMIT, bios, strlen(bios), o); }

/* The rendered value: the message before the traceback. */
static size_t head_len(const outcome *o) { return o->tb == SIZE_MAX ? o->len : o->tb; }
static int head_is(const outcome *o, const char *want)
{
  size_t n = strlen(want);
  return head_len(o) == n && memcmp(o->msg, want, n) == 0;
}
static int msg_is(const outcome *o, const char *want)
{
  size_t n = strlen(want);
  return o->len == n && memcmp(o->msg, want, n) == 0;
}
static int msg_has(const outcome *o, const char *part)
{
  size_t n = strlen(part), i;
  for (i = 0; i + n <= o->len; i++)
    if (memcmp(o->msg + i, part, n) == 0) return 1;
  return 0;
}
static int tb_has(const outcome *o, const char *part)
{
  size_t n = strlen(part), i;
  if (o->tb == SIZE_MAX) return 0;
  for (i = o->tb; i + n <= o->len; i++)
    if (memcmp(o->msg + i, part, n) == 0) return 1;
  return 0;
}
static const char *show(const outcome *o, char *buf, size_t cap) { return esc(o->msg, o->len, buf, cap); }

/* One check: the bios ran to status st (load OK, freed OK) and its rendered value is head. */
static void expect(const char *name, host *h, const char *bios, int st, const char *head)
{
  outcome o;
  char b[1200];
  run(h, bios, &o);
  check(o.load_st == CM_ST_OK && o.st == st && o.free_st == CM_ST_OK && head_is(&o, head), name,
        "load %d, resume %d (want %d), free %d, message \"%s\"", o.load_st, o.st, st, o.free_st,
        show(&o, b, sizeof(b)));
  out_free(&o);
}

/* Number of "\n\t" frame lines in the traceback, and whether line 13 is "...". */
static int tb_lines(const outcome *o, int *dots_at)
{
  size_t i;
  int n = 0;
  *dots_at = 0;
  if (o->tb == SIZE_MAX) return -1;
  for (i = o->tb; i + 1 < o->len; i++) {
    if (o->msg[i] == '\n' && o->msg[i + 1] == '\t') {
      n++;
      if (i + 5 <= o->len && memcmp(o->msg + i, "\n\t...", 5) == 0 && (i + 5 == o->len || o->msg[i + 5] == '\n'))
        *dots_at = n;
    }
  }
  return n;
}

/* -- 1. Allow-lists -------------------------------------------------------------- */

typedef struct keys {
  char g[4096], loaded[2048], reg[1024];
  int nonstring_g, nonstring_loaded, preload_type, preload_n;
  int jit_on, maxmcode;
  char loaded_bad[256];   /* the _LOADED entries that are not the expected table */
} keys;

static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* The sorted string keys of the table at absolute index t, joined by spaces. Non-string keys are counted. */
static void join_keys(lua_State *L, int t, char *out, size_t cap, int *nonstring)
{
  char *names[1024];
  int n = 0, i;
  size_t k = 0;
  lua_pushnil(L);
  while (lua_next(L, t)) {
    if (lua_type(L, -2) == LUA_TSTRING) {
      size_t len;
      const char *s = lua_tolstring(L, -2, &len);
      if (n < 1024) {
        names[n] = (char *)xmalloc(len + 1);
        memcpy(names[n], s, len + 1);
        n++;
      }
    } else if (nonstring) {
      (*nonstring)++;
    }
    lua_pop(L, 1);
  }
  qsort(names, (size_t)n, sizeof(names[0]), cmp_str);
  for (i = 0; i < n; i++) {
    size_t l = strlen(names[i]);
    if (k + l + 2 < cap) {
      if (i) out[k++] = ' ';
      memcpy(out + k, names[i], l);
      k += l;
    }
    free(names[i]);
  }
  out[k] = '\0';
}

static int keys_body(lua_State *L)
{
  keys *k = (keys *)lua_touserdata(L, 1);
  lua_settop(L, 0);
  lua_pushvalue(L, LUA_GLOBALSINDEX);
  join_keys(L, 1, k->g, sizeof(k->g), &k->nonstring_g);
  lua_getfield(L, LUA_REGISTRYINDEX, "_LOADED");
  join_keys(L, 2, k->loaded, sizeof(k->loaded), &k->nonstring_loaded);
  lua_pushvalue(L, LUA_REGISTRYINDEX);
  join_keys(L, 3, k->reg, sizeof(k->reg), NULL);
  lua_getfield(L, LUA_REGISTRYINDEX, "_PRELOAD");
  k->preload_type = lua_type(L, 4);
  if (k->preload_type == LUA_TTABLE) {
    lua_pushnil(L);
    while (lua_next(L, 4)) { k->preload_n++; lua_pop(L, 1); }
  }
  /* Each _LOADED entry is the very table that _G has (an API table under its module name, M1.md section 3.7
  ** load_body step 5), and _LOADED.bit, which _G no longer has, is still the bit library.
  */
  {
    static const char *const pairs[][2] = {
      {"t", "t"}, {"aliasmod", "alias1"}, {"emptymod", "empty"}, {"_G", "_G"}, {"string", "string"},
      {"table", "table"}, {"math", "math"}, {"coroutine", "coroutine"}
    };
    size_t i, at = 0;
    for (i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
      lua_getfield(L, 2, pairs[i][0]);
      lua_getfield(L, 1, pairs[i][1]);
      if (lua_type(L, -1) != LUA_TTABLE || !lua_rawequal(L, -1, -2))
        at += (size_t)snprintf(k->loaded_bad + at, sizeof(k->loaded_bad) - at, "%s ", pairs[i][0]);
      lua_pop(L, 2);
      if (at >= sizeof(k->loaded_bad)) at = sizeof(k->loaded_bad) - 1;
    }
    lua_getfield(L, 2, "bit");
    if (lua_type(L, -1) == LUA_TTABLE) lua_getfield(L, -1, "band");
    if (lua_type(L, -1) != LUA_TFUNCTION) snprintf(k->loaded_bad + at, sizeof(k->loaded_bad) - at, "bit");
  }
  lua_settop(L, 0);
  k->jit_on = (L2J(L)->flags & JIT_F_ON) != 0;
  k->maxmcode = (int)L2J(L)->param[JIT_P_maxmcode];
  return 0;
}

static const char WANT_G[] =
  "_G _VERSION alias1 alias2 assert coroutine empty error getfenv getmetatable ipairs load loadstring math next "
  "pairs pcall rawequal rawget rawlen rawset select setfenv setmetatable string t table term tonumber tostring type "
  "unpack xpcall";
static const char WANT_LOADED[] = "_G aliasmod bit coroutine emptymod math string t table";
static const char WANT_REG[] = "_LOADED _PRELOAD";

static void test_allow_lists(void)
{
  host h;
  keys k;
  cm_machine *m;
  int st, cp;
  host_init(&h);
  memset(&k, 0, sizeof(k));
  m = cm_new(LIMIT, KEY);
  acct_note(m, "after cm_new");
  st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"", 0);
  acct_note(m, "after cm_load");
  cp = lua_cpcall((lua_State *)cm_test_state(m), keys_body, &k);
  check(st == CM_ST_OK && cp == 0, "1 allow-lists: state inspected", "load %d, inspection %d", st, cp);
  check(strcmp(k.g, WANT_G) == 0 && k.nonstring_g == 0, "1 allow-lists: keys of _G",
        "got \"%s\" (%d non-string keys)", k.g, k.nonstring_g);
  check(strcmp(k.loaded, WANT_LOADED) == 0 && k.nonstring_loaded == 0, "1 allow-lists: keys of _LOADED",
        "got \"%s\" (%d non-string keys)", k.loaded, k.nonstring_loaded);
  check(k.loaded_bad[0] == '\0', "1 allow-lists: each _LOADED entry is the table that _G has",
        "entries that differ: %s", k.loaded_bad[0] ? k.loaded_bad : "none");
  check(strcmp(k.reg, WANT_REG) == 0, "1 allow-lists: string keys of the registry", "got \"%s\"", k.reg);
  check(k.preload_type == LUA_TTABLE && k.preload_n == 0, "1 allow-lists: _PRELOAD is an empty table",
        "type %d, %d entries", k.preload_type, k.preload_n);
  check(k.jit_on && k.maxmcode == 256, "1 allow-lists: the JIT is on and maxmcode is 256 KiB",
        "JIT %s, maxmcode %d", k.jit_on ? "on" : "off", k.maxmcode);
  cm_free(m);

  /* The same from Lua: what the removals must have removed (M1.md section 3.15, Tier 2 scenario 17). */
  expect("1 allow-lists: removed globals and string.dump are absent", &h,
         "local names = {'io', 'os', 'package', 'require', 'dofile', 'loadfile', 'collectgarbage', 'gcinfo',\n"
         "  'newproxy', 'print', 'jit', 'debug', 'bit', 'module', 'ffi', 'bit32', 'utf8'}\n"
         "local present = {}\n"
         "for _, n in ipairs(names) do if _G[n] ~= nil then present[#present + 1] = n end end\n"
         "if string.dump ~= nil then present[#present + 1] = 'string.dump' end\n"
         "error('present:' .. table.concat(present, ' '), 0)",
         CM_ST_ERROR, "present:");
  expect("1 allow-lists: API tables, aliases and an empty API", &h,
         "error(tostring(alias1 == alias2) .. ' ' .. type(t.echo) .. ' ' .. type(term.write) .. ' ' ..\n"
         "  tostring(next(empty)) .. ' ' .. tostring(rawequal(_G, _G._G)), 0)",
         CM_ST_ERROR, "true function function nil true");
  host_done(&h);
}

/* -- 2. Load ---------------------------------------------------------------------- */

static int dump_writer(lua_State *L, const void *p, size_t n, void *ud)
{
  (void)L;
  cb_mem((cm_buf *)ud, p, n);
  return 0;
}

static void load_case(const char *name, const unsigned char *spec, size_t slen, const char *bios, size_t blen,
                      int want_st, const char *want_msg)
{
  outcome o;
  char b[600];
  cm_machine *m = cm_new(LIMIT, KEY);
  out_init(&o);
  o.load_st = cm_load(m, spec, slen, (const unsigned char *)bios, blen);
  out_msg(&o, m);
  o.free_st = cm_free(m);
  check(o.load_st == want_st && o.free_st == CM_ST_OK && (want_msg == NULL || msg_is(&o, want_msg)) &&
        (want_st == CM_ST_OK || o.tb == SIZE_MAX), name, "load %d (want %d), msg_tb %s, message \"%s\"", o.load_st,
        want_st, o.tb == SIZE_MAX ? "none" : "set", show(&o, b, sizeof(b)));
  out_free(&o);
}

static void test_load(void)
{
  cm_buf bc = {0}, big = {0};
  lua_State *L2;
  cm_machine *m;
  outcome o;
  host h;
  char b[600];
  int i, st;

  load_case("2 load: a bios loads", g_spec.data, g_spec.len, "return", 6, CM_ST_OK, "");
  load_case("2 load: syntax error", g_spec.data, g_spec.len, "x = = 1", 7, CM_ST_ERROR,
            "bios.lua:1: unexpected symbol near '='");
  load_case("2 load: a chunk starting with ESC is refused", g_spec.data, g_spec.len, "\033LJ\002\000", 5,
            CM_ST_ERROR, "attempt to load a binary chunk");
  /* Real LuaJIT bytecode, from a separate plain state. */
  L2 = luaL_newstate();
  if (L2 != NULL && luaL_loadstring(L2, "return 1") == 0) lua_dump(L2, dump_writer, &bc);
  if (L2 != NULL) lua_close(L2);
  load_case("2 load: real bytecode is refused", g_spec.data, g_spec.len, (const char *)bc.data, bc.len,
            CM_ST_ERROR, "attempt to load a binary chunk");
  cb_free(&bc);
  load_case("2 load: a 0-byte bios loads", g_spec.data, g_spec.len, "", 0, CM_ST_OK, "");
  host_init(&h);
  run_len(&h, LIMIT, NULL, 0, &o);
  check(o.load_st == CM_ST_OK && o.st == CM_ST_RETURNED && o.len == 0 && o.free_st == CM_ST_OK,
        "2 load: a 0-byte bios returns RETURNED", "load %d, resume %d, message \"%s\"", o.load_st, o.st,
        show(&o, b, sizeof(b)));
  out_free(&o);
  load_case("2 load: an empty spec is corrupt", NULL, 0, "", 0, CM_ST_ERROR, "CCLuaJIT: corrupt API table description");
  load_case("2 load: a truncated spec is corrupt", g_spec.data, g_spec.len - 1, "", 0, CM_ST_ERROR,
            "CCLuaJIT: corrupt API table description");
  /* 65,536 methods load; 65,537 and 70,000 do not. */
  for (i = 0; i < 3; i++) {
    uint32_t n = i == 0 ? 65536u : i == 1 ? 65537u : 70000u, k;
    char nm[16];
    big.len = 0;
    cb_u32(&big, 1); cb_u32(&big, 1); cb_strz(&big, "many"); cb_u8(&big, 0); cb_u32(&big, n);
    for (k = 0; k < n; k++) { snprintf(nm, sizeof(nm), "m%u", (unsigned)k); cb_strz(&big, nm); cb_u8(&big, 0); }
    if (i == 0) {
      load_case("2 load: a spec with 65,536 methods loads", big.data, big.len, "", 0, CM_ST_OK, "");
    } else {
      load_case(i == 1 ? "2 load: a spec with 65,537 methods is corrupt"
                       : "2 load: a spec with 70,000 methods is corrupt",
                big.data, big.len, "", 0, CM_ST_ERROR, "CCLuaJIT: corrupt API table description");
    }
  }
  cb_free(&big);
  {
    cm_buf s = {0};
    cb_u32(&s, 1); cb_u32(&s, 1); cb_strz(&s, "x"); cb_u8(&s, 0); cb_u32(&s, 1); cb_strz(&s, "m"); cb_u8(&s, 2);
    load_case("2 load: unknown method flag bits are corrupt", s.data, s.len, "", 0, CM_ST_ERROR,
              "CCLuaJIT: corrupt API table description");
    s.len = 0;
    cb_u32(&s, 1); cb_u32(&s, 1); cb_strz(&s, "x"); cb_u8(&s, 2); cb_u32(&s, 0);
    load_case("2 load: hasModule 2 is corrupt", s.data, s.len, "", 0, CM_ST_ERROR,
              "CCLuaJIT: corrupt API table description");
    s.len = 0;
    cb_u32(&s, 1); cb_u32(&s, 1);
    cb_u32(&s, 257); for (i = 0; i < 257; i++) cb_u8(&s, 'a');
    cb_u8(&s, 0); cb_u32(&s, 0);
    load_case("2 load: a 257-byte name is corrupt", s.data, s.len, "", 0, CM_ST_ERROR,
              "CCLuaJIT: corrupt API table description");
    s.len = 0;
    cb_u32(&s, 1); cb_u32(&s, 1);
    cb_u32(&s, 256); for (i = 0; i < 256; i++) cb_u8(&s, 'a');
    cb_u8(&s, 0); cb_u32(&s, 0);
    load_case("2 load: a 256-byte name loads", s.data, s.len, "", 0, CM_ST_OK, "");
    cb_u8(&s, 0);
    load_case("2 load: a trailing byte after the spec is corrupt", s.data, s.len, "", 0, CM_ST_ERROR,
              "CCLuaJIT: corrupt API table description");
    s.len = 0;
    cb_u32(&s, 0xffffffffu);
    load_case("2 load: napi 0xFFFFFFFF is corrupt", s.data, s.len, "", 0, CM_ST_ERROR,
              "CCLuaJIT: corrupt API table description");
    cb_free(&s);
  }

  /* Misuse: a second load, a load after a failed load, bad arguments, no machine. */
  m = cm_new(LIMIT, KEY);
  st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  out_init(&o);
  o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  out_msg(&o, m);
  check(st == CM_ST_OK && o.load_st == CM_ST_INTERNAL && msg_is(&o, "bios is already loaded") && o.tb == SIZE_MAX,
        "2 load: a second load is INTERNAL", "first %d, second %d \"%s\"", st, o.load_st, show(&o, b, sizeof(b)));
  check(cm_free(m) == CM_ST_OK, "2 load: freed after a second load", NULL);
  m = cm_new(LIMIT, KEY);
  st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"x = = 1", 7);
  o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  out_msg(&o, m);
  check(st == CM_ST_ERROR && o.load_st == CM_ST_INTERNAL && msg_is(&o, "machine is dead"),
        "2 load: a load after a failed load is INTERNAL", "first %d, second %d \"%s\"", st, o.load_st,
        show(&o, b, sizeof(b)));
  o.st = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(o.st == CM_ST_INTERNAL && msg_is(&o, "machine is dead") && o.tb == SIZE_MAX,
        "2 load: a resume after a failed load is INTERNAL", "resume %d \"%s\"", o.st, show(&o, b, sizeof(b)));
  cm_free(m);
  m = cm_new(LIMIT, KEY);
  o.load_st = cm_load(m, NULL, 5, (const unsigned char *)"", 0);
  out_msg(&o, m);
  st = cm_load(m, g_spec.data, g_spec.len, NULL, 3);
  check(o.load_st == CM_ST_INTERNAL && st == CM_ST_INTERNAL && msg_is(&o, "bad load arguments"),
        "2 load: NULL inputs with a length are INTERNAL", "%d, %d \"%s\"", o.load_st, st, show(&o, b, sizeof(b)));
  st = cm_load(m, g_spec.data, (size_t)CM_WIRE_MAX + 1, (const unsigned char *)"", 0);
  check(st == CM_ST_INTERNAL, "2 load: a spec above CM_WIRE_MAX is INTERNAL", "%d", st);
  st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  check(st == CM_ST_OK, "2 load: the machine still loads after refused calls", "%d", st);
  cm_free(m);
  out_free(&o);
  {
    size_t len = 99, tb = 0;
    const unsigned char *p = cm_message(NULL, &len, &tb);
    check(cm_load(NULL, g_spec.data, g_spec.len, (const unsigned char *)"", 0) == CM_ST_INTERNAL &&
          cm_resume(NULL, host_call, &h, NULL, 0) == CM_ST_INTERNAL && cm_free(NULL) == CM_ST_OK &&
          p != NULL && len == 0 && tb == SIZE_MAX, "2 load: a NULL machine", NULL);
  }
  host_done(&h);
}

/* -- 3. Spec fuzz ------------------------------------------------------------------- */

/* Mutates d[0..len) in place (1 to 3 operations); returns the new length (at most cap). */
static size_t mutate(uint64_t *rs, unsigned char *d, size_t len, size_t cap)
{
  static const unsigned char bytes[] = {0, 1, 2, 3, 4, 5, 15, 0x7f, 0x80, 0xff};
  static const uint32_t words[] = {0, 1, 2, 255, 256, 257, 65535, 65536, 65537, 0x7fffffffu, 0x80000000u,
                                   0xfffffffeu, 0xffffffffu};
  int ops = 1 + (int)(rnd(rs) % 3);
  while (ops-- > 0) {
    uint64_t r = rnd(rs);
    switch (r % 8) {
    case 0: if (len) d[(r >> 8) % len] ^= (unsigned char)(1u << ((r >> 40) % 8)); break;
    case 1: if (len) d[(r >> 8) % len] = (unsigned char)(r >> 48); break;
    case 2: if (len) d[(r >> 8) % len] = bytes[(r >> 40) % sizeof(bytes)]; break;
    case 3:
      if (len >= 4) {
        size_t at = (size_t)((r >> 8) % (len - 3));
        uint32_t w = (r >> 60) % 4 == 0 ? (uint32_t)(len - at) + (uint32_t)((r >> 40) % 5) - 2
                                         : words[(r >> 40) % (sizeof(words) / sizeof(words[0]))];
        d[at] = (unsigned char)w; d[at + 1] = (unsigned char)(w >> 8);
        d[at + 2] = (unsigned char)(w >> 16); d[at + 3] = (unsigned char)(w >> 24);
      }
      break;
    case 4: if (len) len = (size_t)((r >> 8) % len); break;
    case 5: {
      size_t k = 1 + (size_t)((r >> 8) % 8), i;
      if (len + k <= cap) for (i = 0; i < k; i++) d[len++] = (unsigned char)rnd(rs);
      break;
    }
    case 6:
      if (len) {
        size_t at = (size_t)((r >> 8) % len), k = 1 + (size_t)((r >> 40) % 8);
        if (k > len - at) k = len - at;
        memmove(d + at, d + at + k, len - at - k);
        len -= k;
      }
      break;
    default:
      if (len) {
        size_t at = (size_t)((r >> 8) % len), k = 1 + (size_t)((r >> 40) % 16);
        if (k > len - at) k = len - at;
        if (len + k <= cap) {
          memmove(d + at + k, d + at, len - at);
          memcpy(d + at, d + at + k, k);
          len += k;
        }
      }
      break;
    }
  }
  return len;
}

typedef struct names_ctx { const refname *names; int n, missing; } names_ctx;

/* Every API name of a loaded spec is a table in _G. */
static int names_body(lua_State *L)
{
  names_ctx *c = (names_ctx *)lua_touserdata(L, 1);
  int i;
  for (i = 0; i < c->n; i++) {
    lua_pushlstring(L, (const char *)c->names[i].s, c->names[i].len);
    lua_rawget(L, LUA_GLOBALSINDEX);
    if (lua_type(L, -1) != LUA_TTABLE) c->missing++;
    lua_pop(L, 1);
  }
  return 0;
}

static void test_spec_fuzz(int cases)
{
  uint64_t rs = UINT64_C(0x5eed0001);
  size_t cap = g_spec.len + 512;
  unsigned char *buf = (unsigned char *)xmalloc(cap);
  refname *names = (refname *)xmalloc(sizeof(refname) * 1024);
  long loaded = 0, corrupt = 0, other = 0, disagree = 0, badnames = 0;
  char first[900] = "", b[600];
  double t0 = now_s();
  int i;
  for (i = 0; i < cases; i++) {
    size_t len, mlen;
    uint32_t nfn;
    int nn, valid, st;
    const unsigned char *msg;
    cm_machine *m;
    memcpy(buf, g_spec.data, g_spec.len);
    len = mutate(&rs, buf, g_spec.len, cap);
    valid = ref_spec(buf, len, &nfn, names, 1024, &nn);
    m = cm_new(LIMIT, KEY);
    st = cm_load(m, buf, len, (const unsigned char *)"return", 6);
    msg = cm_message(m, &mlen, NULL);
    if (st == CM_ST_OK) {
      names_ctx c;
      loaded++;
      if (!valid) disagree++;
      c.names = names; c.n = nn; c.missing = 0;
      if (lua_cpcall((lua_State *)cm_test_state(m), names_body, &c) != 0 || c.missing) badnames++;
    } else if (st == CM_ST_ERROR && mlen == 39 && memcmp(msg, "CCLuaJIT: corrupt API table description", 39) == 0) {
      corrupt++;
      if (valid) disagree++;
    } else {
      other++;
      if (!first[0]) snprintf(first, sizeof(first), "case %d: status %d \"%s\"", i, st, esc(msg, mlen, b, sizeof(b)));
    }
    if (cm_free(m) != CM_ST_OK) other++;
  }
  check(other == 0 && disagree == 0 && badnames == 0 && loaded > 0 && corrupt > 0, "3 spec fuzz",
        "%d seeded mutations: %ld loaded, %ld corrupt, %ld other, %ld disagree with the reference checker, "
        "%ld loaded without all API tables (%.1f s)%s%s", cases, loaded, corrupt, other, disagree, badnames,
        now_s() - t0, first[0] ? "; first other: " : "", first);
  free(buf);
  free(names);
}

/* -- 4. Resume ------------------------------------------------------------------------ */

static void test_resume(void)
{
  host h;
  cm_machine *m;
  outcome o;
  char b[600];
  int st1, st2, st3, top1, top2, top3;

  host_init(&h);
  m = cm_new(LIMIT, KEY);
  h.m = m;
  out_init(&o);
  o.load_st = load_z(m, "term.write('a')\ncoroutine.yield()\nterm.write('b')\ncoroutine.yield(1, 2, 3)\n"
                        "error('after', 0)");
  acct_note(m, "after cm_load");
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  acct_note(m, "after the first YIELD");
  top1 = cm_test_cotop_resume(m);
  check(o.load_st == CM_ST_OK && st1 == CM_ST_YIELD && o.len == 0 && o.tb == SIZE_MAX && strcmp(h.log, "a") == 0 &&
        top1 == 1, "4 resume: YIELD", "load %d, resume %d, log \"%s\", lua_gettop(co) before it %d (want 1: the bios)",
        o.load_st, st1, h.log, top1);
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  top2 = cm_test_cotop_resume(m);
  acct_note(m, "after the second YIELD");
  st3 = cm_resume(m, host_call, &h, NULL, 0);
  top3 = cm_test_cotop_resume(m);
  out_msg(&o, m);
  acct_note(m, "after ERROR");
  check(st2 == CM_ST_YIELD && st3 == CM_ST_ERROR && head_is(&o, "after") && strcmp(h.log, "ab") == 0,
        "4 resume: YIELD with values, then ERROR", "%d, %d \"%s\", log \"%s\"", st2, st3, show(&o, b, sizeof(b)),
        h.log);
  /* S2 relies on it for the size bound of an event (M1.md section 3.7 resume_body step 5, F19, D19; S2.md F23). */
  check(top2 == 0 && top3 == 0, "4 resume: the bios coroutine's stack is empty after a YIELD",
        "lua_gettop(co) when the next resume starts: %d after yield(), %d after yield(1, 2, 3)", top2, top3);
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st1 == CM_ST_INTERNAL && msg_is(&o, "machine is dead") && o.tb == SIZE_MAX,
        "4 resume: resume after ERROR is INTERNAL", "%d \"%s\"", st1, show(&o, b, sizeof(b)));
  check(cm_free(m) == CM_ST_OK, "4 resume: freed after ERROR", NULL);

  m = cm_new(LIMIT, KEY);
  h.m = m;
  o.load_st = load_z(m, "term.write('x')");
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st1 == CM_ST_RETURNED && o.len == 0, "4 resume: RETURNED", "%d \"%s\"", st1, show(&o, b, sizeof(b)));
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st1 == CM_ST_INTERNAL && msg_is(&o, "machine is dead"), "4 resume: resume after RETURNED is INTERNAL",
        "%d \"%s\"", st1, show(&o, b, sizeof(b)));
  cm_free(m);

  m = cm_new(LIMIT, KEY);
  h.m = m;
  o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  st1 = cm_resume(m, host_call, &h, (const unsigned char *)"x", 1);
  out_msg(&o, m);
  check(st1 == CM_ST_INTERNAL && msg_is(&o, "corrupt event") && o.tb == SIZE_MAX,
        "4 resume: the 1-byte event \"x\" is a malformed record", "%d \"%s\"", st1, show(&o, b, sizeof(b)));
  st1 = cm_resume(m, host_call, &h, (const unsigned char *)"", 0);
  out_msg(&o, m);
  check(st1 == CM_ST_INTERNAL && msg_is(&o, "corrupt event") && o.tb == SIZE_MAX,
        "4 resume: a non-NULL empty event is a malformed record", "%d \"%s\"", st1, show(&o, b, sizeof(b)));
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st1 == CM_ST_RETURNED, "4 resume: the machine was not touched by the refused events", "%d", st1);
  check(o.len == 0 && o.tb == SIZE_MAX, "4 resume: RETURNED after an INTERNAL message leaves the message empty",
        "\"%s\", msg_tb %ld", show(&o, b, sizeof(b)), o.tb == SIZE_MAX ? -1L : (long)o.tb);
  cm_free(m);

  /* After a YIELD the message is the filter record (S2): a text left over from an earlier call would be a wrong
  ** filter. An empty message means no filter.
  */
  m = cm_new(LIMIT, KEY);
  h.m = m;
  o.load_st = load_z(m, "coroutine.yield()\ncoroutine.yield()\nerror('x', 0)");
  st1 = cm_resume(m, host_call, &h, (const unsigned char *)"x", 1);
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(o.load_st == CM_ST_OK && st1 == CM_ST_INTERNAL && st2 == CM_ST_YIELD && o.len == 0 && o.tb == SIZE_MAX,
        "4 resume: YIELD after an INTERNAL refusal has an empty message (no filter)", "%d, %d, %d \"%s\"",
        o.load_st, st1, st2, show(&o, b, sizeof(b)));
  st1 = cm_resume(m, host_call, &h, (const unsigned char *)"x", 1);
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st1 == CM_ST_INTERNAL && st2 == CM_ST_YIELD && o.len == 0 && o.tb == SIZE_MAX,
        "4 resume: the same after a YIELD", "%d, %d \"%s\"", st1, st2, show(&o, b, sizeof(b)));
  cm_free(m);

  m = cm_new(LIMIT, KEY);
  h.m = m;
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  check(st1 == CM_ST_ERROR && msg_is(&o, "bios coroutine missing") && st2 == CM_ST_INTERNAL,
        "4 resume: resume without a load", "%d \"%s\", then %d", st1, show(&o, b, sizeof(b)), st2);
  cm_free(m);

  h.loglen = 0; h.log[0] = '\0';
  m = cm_new(LIMIT, KEY);
  h.m = m;
  o.load_st = load_z(m, "local co = coroutine.wrap(function() term.write('in') coroutine.yield() term.write('2') end)\n"
                        "co()\ncoroutine.yield()\nco()\nerror('x', 0)");
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(o.load_st == CM_ST_OK && st1 == CM_ST_YIELD && st2 == CM_ST_ERROR && head_is(&o, "x") &&
        strcmp(h.log, "in2") == 0,
        "4 resume: host calls and yields of a nested coroutine", "%d %d %d \"%s\" log \"%s\"", o.load_st, st1, st2,
        show(&o, b, sizeof(b)), h.log);
  cm_free(m);
  out_free(&o);
  host_done(&h);
}

/* -- 5. render_error and append_traceback -------------------------------------------- */

/* The value before the traceback matches "<type>: " and 8 lowercase hex digits. */
static int is_hashed(const outcome *o, const char *type)
{
  size_t tl = strlen(type), i, n = head_len(o);
  if (n != tl + 10 || memcmp(o->msg, type, tl) != 0 || o->msg[tl] != ':' || o->msg[tl + 1] != ' ') return 0;
  for (i = tl + 2; i < n; i++)
    if (!((o->msg[i] >= '0' && o->msg[i] <= '9') || (o->msg[i] >= 'a' && o->msg[i] <= 'f'))) return 0;
  return 1;
}

/* The keyed hash of render_error, written again here: MurmurHash3's fmix64 of (pointer XOR id_key), folded to 32
** bits by XOR of its halves. It pins machine.c's choice, so a hash without the key, or the plain address, fails.
*/
static uint32_t t_mix32(uint64_t x)
{
  x ^= x >> 33;
  x *= UINT64_C(0xff51afd7ed558ccd);
  x ^= x >> 33;
  x *= UINT64_C(0xc4ceb9fe1a85ec53);
  x ^= x >> 33;
  return (uint32_t)(x >> 32) ^ (uint32_t)x;
}

/* lua_topointer and the type of the global named c->name. */
typedef struct ptr_ctx { const char *name; const void *p; int type; } ptr_ctx;
static int ptr_body(lua_State *L)
{
  ptr_ctx *c = (ptr_ctx *)lua_touserdata(L, 1);
  lua_getfield(L, LUA_GLOBALSINDEX, c->name);
  c->type = lua_type(L, -1);
  c->p = lua_topointer(L, -1);
  return 0;
}

/* unref(): removes every thread from the registry. From S4 the bios can do this to the reference of its own
** coroutine through debug.getregistry (M1.md section 6); this C function stands in for it.
*/
static int t_unref(lua_State *L)
{
  lua_pushnil(L);
  while (lua_next(L, LUA_REGISTRYINDEX)) {
    if (lua_type(L, -1) == LUA_TTHREAD) {
      lua_pop(L, 1);
      lua_pushvalue(L, -1);
      lua_pushnil(L);
      lua_rawset(L, LUA_REGISTRYINDEX);
    } else {
      lua_pop(L, 1);
    }
  }
  return 0;
}
static int unref_setup_body(lua_State *L)
{
  lua_pushcfunction(L, t_unref);
  lua_setfield(L, LUA_GLOBALSINDEX, "unref");
  return 0;
}

/* *ud = the type of _G.w[1] (-1 if w is not a table). Makes no allocation that could run a GC step. */
static int weak_body(lua_State *L)
{
  int *type = (int *)lua_touserdata(L, 1);
  *type = -1;
  lua_getfield(L, LUA_GLOBALSINDEX, "w");
  if (lua_type(L, -1) == LUA_TTABLE) {
    lua_rawgeti(L, -1, 1);
    *type = lua_type(L, -1);
  }
  return 0;
}

static void tb_frames(const char *name, host *h, const char *bios, int want_lines, int want_dots)
{
  outcome o;
  char b[1200];
  int dots, n;
  run(h, bios, &o);
  n = tb_lines(&o, &dots);
  check(o.st == CM_ST_ERROR && n == want_lines && dots == want_dots && tb_has(&o, "\n\tbios.lua:") &&
        o.len >= 15 && memcmp(o.msg + o.len - 15, ": in main chunk", 15) == 0 &&
        !tb_has(&o, "0x") && !tb_has(&o, "[builtin"), name,
        "status %d, %d lines (want %d), \"...\" at %d (want %d): \"%s\"",
        o.st, n, want_lines, dots, want_dots, show(&o, b, sizeof(b)));
  out_free(&o);
}

static void test_errors(void)
{
  host h;
  outcome o;
  char b[1600];
  int i;

  host_init(&h);
  run(&h, G1_BIOS, &o);
  check(o.st == CM_ST_ERROR && msg_is(&o, G1_MSG) && o.tb == 16 && strcmp(h.log, "hi") == 0,
        "5 traceback: G1 bios, exact text and msg_tb 16", "status %d, msg_tb %ld, log \"%s\", \"%s\"", o.st,
        o.tb == SIZE_MAX ? -1L : (long)o.tb, h.log, show(&o, b, sizeof(b)));
  out_free(&o);

  /* render_error, one type at a time. */
  expect("5 render: nil", &h, "error(nil)", CM_ST_ERROR, "nil");
  expect("5 render: error() is nil", &h, "error()", CM_ST_ERROR, "nil");
  expect("5 render: true", &h, "error(true)", CM_ST_ERROR, "true");
  expect("5 render: false", &h, "error(false)", CM_ST_ERROR, "false");
  expect("5 render: a number at level 0", &h, "error(42, 0)", CM_ST_ERROR, "42");
  expect("5 render: a fraction", &h, "error(1.5, 0)", CM_ST_ERROR, "1.5");
  expect("5 render: error(42) (LuaJIT adds a position, F6)", &h, "error(42)", CM_ST_ERROR, "bios.lua:1: 42");
  run(&h, "error('a\\0b\\255', 0)", &o);
  check(o.st == CM_ST_ERROR && head_len(&o) == 4 && memcmp(o.msg, "a\0b\377", 4) == 0, "5 render: NUL and 0xFF bytes",
        "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "error({})", &o);
  check(o.st == CM_ST_ERROR && is_hashed(&o, "table"), "5 render: a table is \"table: %08x\"", "\"%s\"",
        show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "error(function() end)", &o);
  check(o.st == CM_ST_ERROR && is_hashed(&o, "function"), "5 render: a function", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "error(coroutine.create(function() end))", &o);
  check(o.st == CM_ST_ERROR && is_hashed(&o, "thread"), "5 render: a thread", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  h.marks = 0;
  run(&h, "error(setmetatable({}, {__tostring = function() t.mark() return 'x' end,\n"
          "  __index = function() t.mark() end, __concat = function() t.mark() end}))", &o);
  check(o.st == CM_ST_ERROR && is_hashed(&o, "table") && h.marks == 0, "5 render: __tostring is never run",
        "marks %d, \"%s\"", h.marks, show(&o, b, sizeof(b)));
  out_free(&o);
  {
    /* The text is exactly the keyed hash of the table's address: never the address itself, and different under
    ** another key (M1.md section 3.7 render_error, I7).
    */
    static const uint64_t hkeys[2] = {1, KEY};
    for (i = 0; i < 2; i++) {
      cm_machine *m = cm_new(LIMIT, hkeys[i]);
      ptr_ctx pc;
      char want[48], addr[48], other[48], name[96];
      int cp;
      out_init(&o);
      h.m = m;
      load_z(m, "x = {}\nerror(x)");
      o.st = cm_resume(m, host_call, &h, NULL, 0);
      out_msg(&o, m);
      pc.name = "x"; pc.p = NULL; pc.type = -1;
      cp = lua_cpcall((lua_State *)cm_test_state(m), ptr_body, &pc);
      snprintf(want, sizeof(want), "table: %08x", (unsigned)t_mix32((uint64_t)(uintptr_t)pc.p ^ hkeys[i]));
      snprintf(addr, sizeof(addr), "table: %08x", (unsigned)(uint32_t)(uintptr_t)pc.p);
      snprintf(other, sizeof(other), "table: %08x", (unsigned)t_mix32((uint64_t)(uintptr_t)pc.p ^ hkeys[1 - i]));
      snprintf(name, sizeof(name), "5 render: a table is the hash of its address under key %d", i + 1);
      check(o.st == CM_ST_ERROR && cp == 0 && pc.type == LUA_TTABLE && head_is(&o, want) && !head_is(&o, addr) &&
            strcmp(want, other) != 0, name, "\"%s\", want \"%s\" (address \"%s\", other key \"%s\")",
            show(&o, b, sizeof(b)), want, addr, other);
      cm_free(m);
      out_free(&o);
    }
  }

  /* Frame wording. */
  run(&h, "function g() error('deep2') end\nlocal function l() g() end\nl()", &o);
  check(o.st == CM_ST_ERROR && msg_is(&o, "bios.lua:1: deep2\nstack traceback:\n\t[C]: in function 'error'\n"
                                          "\tbios.lua:1: in function 'g'\n\tbios.lua:2: in local 'l'\n"
                                          "\tbios.lua:3: in main chunk"),
        "5 traceback: global and local function frames", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local t2 = {}\nfunction t2.m() error('m', 0) end\nlocal f = function() t2.m() end\nf()", &o);
  check(o.st == CM_ST_ERROR && head_is(&o, "m") && tb_has(&o, "\n\tbios.lua:2: in field 'm'") &&
        tb_has(&o, "\n\tbios.lua:3: in local 'f'") && tb_has(&o, "\n\tbios.lua:4: in main chunk"),
        "5 traceback: field frames", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local t2 = {}\nfunction t2.m() error('m', 0) end\nlocal f = function() t2.m() end\n"
          "local co = coroutine.wrap(function() f() end)\nco()", &o);
  /* LuaJIT's coroutine.wrap adds the position of its caller to a string error when it re-raises it. */
  check(o.st == CM_ST_ERROR &&
        msg_is(&o, "bios.lua:5: m\nstack traceback:\n\t[C]: in local 'co'\n\tbios.lua:5: in main chunk"),
        "5 traceback: an error re-raised by coroutine.wrap shows the outer frames", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local t2 = {}\nfunction t2:m() error('m', 0) end\nt2:m()", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\n\tbios.lua:2: in method 'm'"), "5 traceback: method frames",
        "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local up = function() error('u', 0) end\nlocal function f() up() end\nf()", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\n\tbios.lua:1: in upvalue 'up'") &&
        tb_has(&o, "\n\tbios.lua:2: in local 'f'"), "5 traceback: upvalue frames", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local t2 = {function() error('anon', 0) end}\nt2[1]()", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\n\tbios.lua:1: in function <bios.lua:1>"),
        "5 traceback: an unnamed Lua function", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "for _, v in pairs({1}) do\n  for k in (function() error('it', 0) end) do end\nend", &o);
  check(o.st == CM_ST_ERROR && head_is(&o, "it") && !tb_has(&o, "(for") && !tb_has(&o, "'('"),
        "5 traceback: a \"(for ...)\" local is no name", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local t = {t.f}; t[1]()", &o);
  check(o.st == CM_ST_ERROR &&
        msg_is(&o, "bios.lua:1: f failed\nstack traceback:\n\t[C]: in ?\n\tbios.lua:1: in main chunk"),
        "5 traceback: an unnamed C closure is \"[C]: in ?\"", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "term.write({})", &o);
  check(o.st == CM_ST_ERROR && msg_is(&o, "bios.lua:1: CCLuaJIT: tables are not supported yet\nstack traceback:\n"
                                          "\t[C]: in field 'write'\n\tbios.lua:1: in main chunk"),
        "5 traceback: a host function frame", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local rm = table.remove\nrm(nil)", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\n\t[C]: in local 'rm'\n\tbios.lua:2: in main chunk") &&
        !tb_has(&o, "[builtin") && !tb_has(&o, "0x"), "5 traceback: a builtin through a local is \"[C]: in local\"",
        "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "({table.remove})[1](nil)", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\nstack traceback:\n\t[C]: in ?\n\tbios.lua:1: in main chunk") &&
        !tb_has(&o, "[builtin") && !tb_has(&o, "0x"), "5 traceback: an unnamed builtin is \"[C]: in ?\"",
        "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  run(&h, "local len = string.len\nlen(nil)", &o);
  check(o.st == CM_ST_ERROR && tb_has(&o, "\n\t[C]: in local 'len'") && !tb_has(&o, "[builtin"),
        "5 traceback: string.len through a local", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  {
    /* A function name is cut to 100 bytes (a 300-byte global name); a chunk name to LuaJIT's 59. */
    cm_buf src = {0};
    char n300[301], want[120], n101[102];
    memset(n300, 'n', 300); n300[300] = '\0';
    memset(n101, 'n', 101); n101[101] = '\0';
    snprintf(want, sizeof(want), "in function '%.100s'", n300);
    cb_cat(&src, "local f = load('error(\"long\", 0)', '=' .. string.rep('n', 300))\n");
    cb_cat(&src, n300);
    cb_cat(&src, " = function() f() end\n");
    cb_cat(&src, n300);
    cb_cat(&src, "()");
    run_len(&h, LIMIT, (const char *)src.data, src.len, &o);
    check(o.st == CM_ST_ERROR && head_is(&o, "long") && tb_has(&o, want) && !msg_has(&o, n101),
          "5 traceback: names cut to 100 bytes", "\"%s\"", show(&o, b, sizeof(b)));
    cb_free(&src);
  }
  out_free(&o);

  /* Elision: 13, 22 and 23 frames print every frame; 24 and 303 frames print 12, "...", 10. The recursion has
  ** k + 1 frames of f, plus error and the main chunk.
  */
  tb_frames("5 traceback: 13 frames, all printed", &h,
            "local function f(n) if n == 0 then error('deep') end f(n - 1) end\nf(10)", 13, 0);
  tb_frames("5 traceback: 22 frames, all printed", &h,
            "local function f(n) if n == 0 then error('deep') end f(n - 1) end\nf(19)", 22, 0);
  tb_frames("5 traceback: 23 frames, all printed", &h,
            "local function f(n) if n == 0 then error('deep') end f(n - 1) end\nf(20)", 23, 0);
  tb_frames("5 traceback: 24 frames give 12, \"...\", 10", &h,
            "local function f(n) if n == 0 then error('deep') end f(n - 1) end\nf(21)", 23, 13);
  tb_frames("5 traceback: a 300-deep recursion gives 12, \"...\", 10", &h,
            "local function f(n) if n == 0 then error('deep') end f(n - 1) end\nf(300)", 23, 13);
  tb_frames("5 traceback: an error 30,000 calls deep", &h,
            "local n = 30000\nlocal function f() if n == 0 then error('deep') end n = n - 1 f() end\nf()", 23, 13);
  tb_frames("5 traceback: a stack overflow", &h, "local function f() f() end\nf()", 23, 13);
  run(&h, "local function f() f() end\nf()", &o);
  /* The top frame raised the overflow and has no line: "<line>:" is left out (M1.md section 3.7). */
  check(o.st == CM_ST_ERROR && msg_has(&o, "stack overflow") &&
        tb_has(&o, "\nstack traceback:\n\tbios.lua: in upvalue 'f'\n\tbios.lua:1: in upvalue 'f'\n"),
        "5 traceback: the overflow message, and a frame without a line", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  /* A frame of 100 or more slots: after the overflow LuaJIT leaves a dummy frame on top, which level -1 would
  ** match, so the frame count must come from level -10 (M1.md section 3.7).
  */
  {
    static const int nlocals[2] = {100, 190};
    for (i = 0; i < 2; i++) {
      cm_buf src = {0};
      char name[120], v[16];
      int k;
      cb_cat(&src, "local function f()\n  local a0");
      for (k = 1; k < nlocals[i]; k++) { snprintf(v, sizeof(v), ", a%d", k); cb_cat(&src, v); }
      cb_cat(&src, " = 1");
      for (k = 1; k < nlocals[i]; k++) cb_cat(&src, ", 1");
      cb_cat(&src, "\n  f()\nend\nf()");
      cb_u8(&src, 0);
      snprintf(name, sizeof(name), "5 traceback: a stack overflow with %d locals per frame gives 12, \"...\", 10",
               nlocals[i]);
      tb_frames(name, &h, (const char *)src.data, 23, 13);
      cb_free(&src);
    }
  }

  /* An error under an exhausted cap still gets its traceback. */
  {
    double used = 0;
    size_t lim = (size_t)4 << 20;
    cm_machine *m = cm_new(lim, KEY);
    out_init(&o);
    h.m = m;
    load_z(m, "local head\nlocal function fill()\n  for i = 1, 1e9 do head = {head} end\nend\nfill()");
    o.st = cm_resume(m, host_call, &h, NULL, 0);
    out_msg(&o, m);
    used = (double)cm_test_used(m);
    note_cotop(&o, m);
    check(o.st == CM_ST_ERROR && head_is(&o, "not enough memory") &&
          tb_has(&o, "\n\tbios.lua: in local 'fill'\n\tbios.lua:5: in main chunk") &&
          used > (double)lim - 4096, "5 traceback: an error under an exhausted cap",
          "status %d, used %.0f of %lu, \"%s\"", o.st, used, (unsigned long)lim, show(&o, b, sizeof(b)));
    cm_free(m);
    out_free(&o);
  }

  /* A number error value when no memory is left: its conversion to text fails, and the error still gets its
  ** traceback (D7); the text is then "not enough memory". A string needs no conversion and keeps its text.
  ** A full collection first leaves no garbage that a GC step could free; t.capnow() then fixes the cap at the
  ** bytes in use.
  */
  {
    static const char *const cap_bios[2] = {"t.capnow()\nerror(12345.5, 0)", "t.capnow()\nerror('plain', 0)"};
    static const char *const cap_want[2] = {
      "not enough memory\nstack traceback:\n\t[C]: in function 'error'\n\tbios.lua:2: in main chunk",
      "plain\nstack traceback:\n\t[C]: in function 'error'\n\tbios.lua:2: in main chunk"
    };
    for (i = 0; i < 2; i++) {
      cm_machine *m = cm_new(LIMIT, KEY);
      out_init(&o);
      h.m = m;
      o.load_st = load_z(m, cap_bios[i]);
      lua_gc((lua_State *)cm_test_state(m), LUA_GCCOLLECT, 0);
      o.st = cm_resume(m, host_call, &h, NULL, 0);
      out_msg(&o, m);
      note_cotop(&o, m);
      check(o.load_st == CM_ST_OK && o.st == CM_ST_ERROR && msg_is(&o, cap_want[i]) && o.tb == (i == 0 ? 17u : 5u),
            i == 0 ? "5 render: a number when no memory is left: \"not enough memory\" and the traceback"
                   : "5 render: a string when no memory is left: the string and the traceback",
            "load %d, status %d, \"%s\"", o.load_st, o.st, show(&o, b, sizeof(b)));
      cm_free(m);
      out_free(&o);
    }
  }

  /* The bios coroutine stays referenced from L while resume_body uses it: even when the registry no longer
  ** refers to it (S4: debug.getregistry), a GC cycle in render_error (the number conversion) must not free it.
  ** GC pause 0 and step multiplier 0 make every GC check run a whole cycle. w[1] is a weak reference to co.
  */
  {
    cm_machine *m = cm_new(LIMIT, KEY);
    lua_State *L;
    int cp, wtype = -2;
    out_init(&o);
    h.m = m;
    o.load_st = load_z(m, "w = setmetatable({(coroutine.running())}, {__mode = 'v'})\nunref()\nerror(12345.5, 0)");
    L = (lua_State *)cm_test_state(m);
    cp = lua_cpcall(L, unref_setup_body, NULL);
    lua_gc(L, LUA_GCSETPAUSE, 0);
    lua_gc(L, LUA_GCSETSTEPMUL, 0);
    lua_gc(L, LUA_GCCOLLECT, 0);
    o.st = cm_resume(m, host_call, &h, NULL, 0);
    out_msg(&o, m);
    if (cp == 0) cp = lua_cpcall(L, weak_body, &wtype);
    check(o.load_st == CM_ST_OK && cp == 0 && o.st == CM_ST_ERROR && wtype == LUA_TTHREAD &&
          msg_is(&o, "12345.5\nstack traceback:\n\t[C]: in function 'error'\n\tbios.lua:3: in main chunk"),
          "5 traceback: the bios coroutine stays alive without its registry reference",
          "load %d, setup %d, status %d, w[1] is %s, \"%s\"", o.load_st, cp, o.st,
          wtype == LUA_TTHREAD ? "the coroutine" : wtype == LUA_TNIL ? "nil (collected)" : "?",
          show(&o, b, sizeof(b)));
    cm_free(m);
    out_free(&o);
  }

  /* A value that fills msg keeps all its bytes; the traceback is cut or left out, never the value. */
  {
    static const struct { size_t n; size_t want_len; int want_tb; } cases[] = {
      {65536, 65536, 0}, {70000, 65536, 0}, {65536 - 10, 65536 - 10, 0}, {65536 - 17, 65536, 1},
      {65536 - 30, 65536 - 13, 1}, {65536 - 60, 0, 1}
    };
    for (i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
      char src[96], name[120];
      size_t k, n = cases[i].n, hl;
      int allx;
      snprintf(src, sizeof(src), "error(string.rep('x', %lu), 0)", (unsigned long)n);
      run(&h, src, &o);
      hl = head_len(&o);
      allx = hl == (n < 65536 ? n : 65536);
      for (k = 0; allx && k < hl; k++) allx = o.msg[k] == 'x';
      snprintf(name, sizeof(name), "5 traceback: a %lu-byte value", (unsigned long)n);
      check(o.st == CM_ST_ERROR && allx && (cases[i].want_tb ? o.tb == n : o.tb == SIZE_MAX) &&
            (cases[i].want_len == 0 || o.len == cases[i].want_len) && o.len <= CM_MSG_MAX &&
            (cases[i].want_len != 0 || tb_has(&o, "\n\t[C]: in function 'error'")), name,
            "status %d, len %lu, msg_tb %ld", o.st, (unsigned long)o.len, o.tb == SIZE_MAX ? -1L : (long)o.tb);
      out_free(&o);
    }
  }
  run(&h, "error('a\\nstack traceback:\\n\\tfake', 0)", &o);
  check(o.st == CM_ST_ERROR && o.tb == 24 && head_is(&o, "a\nstack traceback:\n\tfake"),
        "5 traceback: msg_tb points at the real header", "msg_tb %ld \"%s\"", o.tb == SIZE_MAX ? -1L : (long)o.tb,
        show(&o, b, sizeof(b)));
  out_free(&o);
  check(g_cotop_runs > 20 && g_cotop_errors == 0, "5 traceback: lua_gettop(co) is the same before and after",
        "%ld of %ld runs changed it", g_cotop_errors, g_cotop_runs);
  check(g_tb_leaks == 0, "5 traceback: no traceback so far contains \"0x\" or \"[builtin\"", "%ld of %ld do",
        g_tb_leaks, g_cotop_runs);
  host_done(&h);
}

/* -- 6. Host round trips --------------------------------------------------------------- */

static void raw_case(const char *name, host *h, const void *raw, size_t rawlen, const char *bios, int st,
                     const char *head)
{
  h->raw = (const unsigned char *)raw;
  h->rawlen = rawlen;
  expect(name, h, bios, st, head);
  h->raw = NULL;
  h->rawlen = 0;
}

static void test_host(void)
{
  host h;
  outcome o;
  char b[600];
  cm_buf r = {0};
  int i;
  static const char *const texts[] = {
    "CCLuaJIT: corrupt host reply", "CCLuaJIT: JNI failure in host call", "CCLuaJIT: Java exception in host call",
    "CCLuaJIT: host call returned null", "CCLuaJIT: host reply too large", "CCLuaJIT: not enough memory for host reply"
  };

  host_init(&h);
  run(&h, "term.write(\"hi\")\nerror('w', 0)", &o);
  check(h.req_len == 11 && memcmp(h.req, "\001\000\000\000\004\002\000\000\000hi", 11) == 0,
        "6 host: request bytes of term.write(\"hi\")", "%s", esc(h.req, h.req_len < 64 ? h.req_len : 64, b, sizeof(b)));
  out_free(&o);
  run(&h, "local s = t.echo('\\0\\255a\\0')\nerror(s, 0)", &o);
  check(o.st == CM_ST_ERROR && head_len(&o) == 4 && memcmp(o.msg, "\0\377a\0", 4) == 0,
        "6 host: NUL and 0xFF round trip",
        "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  expect("6 host: every value type round trips", &h,
         "local a, b, c, d, e, f, g, h, i = t.echo(nil, true, false, 1.5, 'x', -0.0, 1/0, 0/0, 2^53)\n"
         "local ok = a == nil and b == true and c == false and d == 1.5 and e == 'x' and 1/f == -1/0 and g == 1/0\n"
         "  and h ~= h and i == 2^53\n"
         "error(tostring(ok) .. ' ' .. select('#', t.echo(nil, nil, nil)) .. ' ' .. select('#', t.echo()), 0)",
         CM_ST_ERROR, "true 3 0");
  expect("6 host: functions and threads are sent as nil", &h,
         "error(t.argc(function() end, coroutine.create(function() end), nil, 1, 's', true, false), 0)",
         CM_ST_ERROR, "0 0 0 3 4 2 1");
  expect("6 host: a table argument raises", &h, "t.argc(1, {})", CM_ST_ERROR,
         "bios.lua:1: CCLuaJIT: tables are not supported yet");
  run(&h, "local ok, e = pcall(t.argc, {})\nerror(tostring(ok) .. '|' .. e, 0)", &o);
  check(o.st == CM_ST_ERROR && msg_has(&o, "false|") && msg_has(&o, "CCLuaJIT: tables are not supported yet"),
        "6 host: a table argument under pcall", "\"%s\"", show(&o, b, sizeof(b)));
  out_free(&o);
  expect("6 host: level 0", &h, "t.err(0, 'lvl0')", CM_ST_ERROR, "lvl0");
  expect("6 host: level 1", &h, "t.err(1, 'lvl1')", CM_ST_ERROR, "bios.lua:1: lvl1");
  expect("6 host: level 2", &h, "local function f()\n  t.err(2, 'lvl2')\nend\nf()", CM_ST_ERROR, "bios.lua:4: lvl2");
  expect("6 host: level 3", &h, "local function g() t.err(3, 'lvl3') end\nlocal function f() g() end\nf()",
         CM_ST_ERROR, "bios.lua:3: lvl3");
  expect("6 host: level -1", &h, "t.err(-1, 'lvl-1')", CM_ST_ERROR, "lvl-1");
  expect("6 host: level 1000", &h, "t.err(1000, 'far')", CM_ST_ERROR, "far");
  expect("6 host: a nil message", &h, "t.err(1)", CM_ST_ERROR, "nil");
  expect("6 host: a nil message under pcall", &h,
         "local ok, e = pcall(t.err, 1)\nerror(tostring(ok) .. ' ' .. type(e), 0)",
         CM_ST_ERROR, "false nil");
  /* luaL_where(L, 1) under pcall: level 1 is pcall's frame, which has no position (F5, Tier 2 scenario 7). */
  expect("6 host: level 1 under pcall has no position (F5)", &h, "local ok, e = pcall(t.err, 1, 'p1')\nerror(e, 0)",
         CM_ST_ERROR, "p1");
  expect("6 host: level 2 under pcall is the caller of pcall", &h, "local ok, e = pcall(t.err, 2, 'p2')\nerror(e, 0)",
         CM_ST_ERROR, "bios.lua:1: p2");
  expect("6 host: a host error is catchable", &h,
         "local ok, e = pcall(t.err, 0, 'caught')\nerror(tostring(ok) .. ' ' .. e .. ' ' .. t.echo('alive'), 0)",
         CM_ST_ERROR, "false caught alive");
  for (i = 0; i <= 6; i++) {
    char src[64], name[96];
    int code = i == 6 ? 99 : i;
    snprintf(src, sizeof(src), "t.code(%d)", code);
    snprintf(name, sizeof(name), "6 host: host status %d", code);
    expect(name, &h, src, CM_ST_ERROR, i == 6 ? "CCLuaJIT: host call failed" : texts[i]);
  }
  expect("6 host: a host status error is level 0 under pcall", &h,
         "local ok, e = pcall(t.code, 2)\nerror(e, 0)", CM_ST_ERROR, "CCLuaJIT: Java exception in host call");
  {
    char want[32];
    snprintf(want, sizeof(want), "%d %d %d", FN_WHICH, FN_WHICH, FN_WHICH + 1);
    expect("6 host: function indices across APIs and aliases", &h,
           "error(alias1.which() .. ' ' .. alias2.which() .. ' ' .. alias1.which2(), 0)", CM_ST_ERROR, want);
  }
  expect("6 host: large numbers round trip", &h,
         "local a, b, c, d = t.echo(2^53 + 2, -2^63, 1e308, 5e-324)\n"
         "error(tostring(a == 2^53 + 2 and b == -2^63 and c == 1e308 and d == 5e-324), 0)", CM_ST_ERROR, "true");
  expect("6 host: a 1 MiB string round trips", &h,
         "local s = string.rep('ab\\0', 349526)\nlocal r = t.echo(s, s)\nerror(tostring(r == s) .. ' ' .. #r, 0)",
         CM_ST_ERROR, "true 1048578");

  /* Raw replies: try to break the decoder. */
  raw_case("6 host: reply count 0xFFFFFFFF", &h, "\000\377\377\377\377", 5, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: a string length past the end", &h, "\000\001\000\000\000\004\010\000\000\000abc", 13, "t.raw()",
           CM_ST_ERROR, "CCLuaJIT: corrupt host reply");
  raw_case("6 host: a string length of 0xFFFFFFFF", &h, "\000\001\000\000\000\004\377\377\377\377abc", 13, "t.raw()",
           CM_ST_ERROR, "CCLuaJIT: corrupt host reply");
  raw_case("6 host: a trailing byte", &h, "\000\000\000\000\000\000", 6, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: an unknown value tag", &h, "\000\001\000\000\000\005", 6, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: a truncated number", &h, "\000\001\000\000\000\003\000\000", 8, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: reply kind 2 (S5 CALLBACK) is refused", &h, "\002\000\000\000\000", 5, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: an empty reply", &h, "", 0, "t.raw()", CM_ST_ERROR, "CCLuaJIT: corrupt host reply");
  raw_case("6 host: an ERROR with a number message", &h, "\001\000\000\000\000\003\000\000\000\000\000\000\000\000", 14,
           "t.raw()", CM_ST_ERROR, "CCLuaJIT: corrupt host reply");
  raw_case("6 host: an ERROR without a message", &h, "\001\001\000\000\000", 5, "t.raw()", CM_ST_ERROR,
           "CCLuaJIT: corrupt host reply");
  raw_case("6 host: an ERROR with level 1000", &h, "\001\350\003\000\000\004\002\000\000\000hi", 12, "t.raw()",
           CM_ST_ERROR, "hi");
  raw_case("6 host: an ERROR with level INT32_MIN", &h, "\001\000\000\000\200\004\002\000\000\000hi", 12, "t.raw()",
           CM_ST_ERROR, "hi");
  /* LUAI_MAXCSTACK (8,000) slots: a C function with no arguments can return 8,000 values, not 8,001. */
  for (i = 0; i < 3; i++) {
    uint32_t n = i == 0 ? 7000 : i == 1 ? 8000 : 8001, k;
    r.len = 0;
    cb_u8(&r, 0); cb_u32(&r, n);
    for (k = 0; k < n; k++) cb_u8(&r, 0);
    if (i == 0) raw_case("6 host: 7,000 results", &h, r.data, r.len, "error('n=' .. select('#', t.raw()), 0)",
                         CM_ST_ERROR, "n=7000");
    else if (i == 1) raw_case("6 host: 8,000 results", &h, r.data, r.len, "error('n=' .. select('#', t.raw()), 0)",
                              CM_ST_ERROR, "n=8000");
    else raw_case("6 host: 8,001 results are too many", &h, r.data, r.len, "t.raw()", CM_ST_ERROR,
                  "bios.lua:1: too many results to return");
  }
  r.len = 0;
  cb_u8(&r, 0); cb_u32(&r, 7990);
  for (i = 0; i < 7990; i++) cb_u8(&r, 0);
  raw_case("6 host: results that do not fit above the arguments", &h, r.data, r.len,
           "local ok, e = pcall(t.raw, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11)\nerror(tostring(ok) .. ' ' .. e, 0)",
           CM_ST_ERROR, "false too many results to return");
  cb_free(&r);
  check(h.bad_req == 0, "6 host: every request was well-formed", "%ld bad of %ld", h.bad_req, h.calls);
  host_done(&h);
}

/* -- 7. Reply fuzz ---------------------------------------------------------------------- */

struct fuzz {
  uint64_t rs;
  long n_random, n_mutated, served;
  int done;
  unsigned char cur[2048];
  size_t curlen;
  refreply exp;
  long got_invalid, got_values, got_error, mismatches;
  char first[900];
};

static size_t gen_random(uint64_t *rs, unsigned char *out)
{
  size_t len = (size_t)(rnd(rs) % 40), i;
  for (i = 0; i < len; i++) out[i] = (unsigned char)rnd(rs);
  if (len > 0) {
    unsigned r = (unsigned)(rnd(rs) % 10);
    if (r < 4) out[0] = 0;
    else if (r < 8) out[0] = 1;
  }
  if (len >= 5 && rnd(rs) % 2) {
    uint32_t c = (uint32_t)(rnd(rs) % 6);
    out[1] = (unsigned char)c; out[2] = out[3] = out[4] = 0;
  }
  for (i = 5; i < len; i++)
    if (rnd(rs) % 3 == 0) out[i] = (unsigned char)(rnd(rs) % 6);
  return len;
}

static void gen_tval(uint64_t *rs, cm_buf *b)
{
  static const uint64_t specials[] = {
    0, UINT64_C(0x8000000000000000), UINT64_C(0x3ff0000000000000), UINT64_C(0xbff8000000000000),
    UINT64_C(0x7ff0000000000000), UINT64_C(0xfff0000000000000), UINT64_C(0x7ff8000000000000),
    UINT64_C(0x7ff8000000000001), UINT64_C(0xfff0000000000001), UINT64_C(0x7fefffffffffffff), 1,
    UINT64_C(0x4340000000000000), UINT64_C(0xfff8000000000000)
  };
  unsigned tag = (unsigned)(rnd(rs) % 5), k;
  cb_u8(b, tag);
  if (tag == 3) {
    uint64_t u = rnd(rs) % 2 ? specials[rnd(rs) % (sizeof(specials) / sizeof(specials[0]))] : rnd(rs);
    double d;
    memcpy(&d, &u, 8);
    cb_f64(b, d);
  } else if (tag == 4) {
    unsigned n = (unsigned)(rnd(rs) % 21);
    cb_u32(b, n);
    for (k = 0; k < n; k++) cb_u8(b, (unsigned)(rnd(rs) % 4 == 0 ? (rnd(rs) % 2 ? 0 : 255) : rnd(rs)));
  }
}

static size_t gen_valid(uint64_t *rs, unsigned char *out, size_t cap)
{
  static const int32_t levels[] = {-5, -1, 0, 1, 2, 3, 4, 1000, INT32_MIN, INT32_MAX};
  cm_buf b = {0};
  size_t len;
  if (rnd(rs) % 10 < 7) {
    uint32_t n = (uint32_t)(rnd(rs) % 10 == 0 ? rnd(rs) % 64 : rnd(rs) % 8), i;
    cb_u8(&b, 0);
    cb_u32(&b, n);
    for (i = 0; i < n; i++) gen_tval(rs, &b);
  } else {
    int32_t level = rnd(rs) % 4 ? levels[rnd(rs) % (sizeof(levels) / sizeof(levels[0]))] : as_i32((uint32_t)rnd(rs));
    uint32_t u;
    memcpy(&u, &level, 4);
    cb_u8(&b, 1);
    cb_u32(&b, u);
    if (rnd(rs) % 4 == 0) {
      cb_u8(&b, 0);
    } else {
      unsigned n = (unsigned)(rnd(rs) % 21), k;
      cb_u8(&b, 4);
      cb_u32(&b, n);
      for (k = 0; k < n; k++) cb_u8(&b, (unsigned)rnd(rs));
    }
  }
  len = b.len < cap ? b.len : cap;
  memcpy(out, b.data, len);
  cb_free(&b);
  return len;
}

static int fuzz_serve(fuzz *fz, cm_buf *rep)
{
  size_t len;
  if (fz->served >= fz->n_random + fz->n_mutated) {
    fz->done = 1;
    reply_none(rep);
    return CM_HOST_OK;
  }
  if (fz->served < fz->n_random) {
    len = gen_random(&fz->rs, fz->cur);
  } else {
    len = gen_valid(&fz->rs, fz->cur, sizeof(fz->cur) - 64);   /* mutate adds at most 16 bytes */
    if (rnd(&fz->rs) % 10 != 0) len = mutate(&fz->rs, fz->cur, len, sizeof(fz->cur));
  }
  fz->served++;
  fz->curlen = len;
  ref_reply(fz->cur, len, &fz->exp);
  cb_mem(rep, fz->cur, len);
  return CM_HOST_OK;
}

/* The error value of an ERROR record with a string under the fuzz bios's "check(pcall(raw))" on line 2: level 2
** is the main chunk, so "bios.lua:2: " comes first; level 1 is pcall's frame and level 3 is past the bottom of the
** coroutine, which give no position; levels 0 and below never do.
*/
static int msg_matches(const tval *got, int32_t level, const tval *s)
{
  if (level != 2) return tv_equal(got, s);
  return got->tag == 4 && got->len == 12 + s->len && memcmp(got->s, "bios.lua:2: ", 12) == 0 &&
         (s->len == 0 || memcmp(got->s + 12, s->s, s->len) == 0);
}

static int fuzz_check(fuzz *fz, host *h, cm_buf *rep)
{
  const tval *a = h->args;
  int n = h->nargs, ok = 0;
  uint32_t i;
  if (fz->done) {
    reply_one(rep, tv_bool(1));
    return CM_HOST_OK;
  }
  switch (fz->exp.kind) {
  case -1:
    fz->got_invalid++;
    ok = n == 2 && a[0].tag == 1 && tv_is_str(&a[1], "CCLuaJIT: corrupt host reply");
    break;
  case 0:
    fz->got_values++;
    ok = n == 1 + (int)fz->exp.n && a[0].tag == 2;
    for (i = 0; ok && i < fz->exp.n; i++) ok = tv_equal(&a[1 + i], &fz->exp.v[i]);
    break;
  default:
    fz->got_error++;
    ok = n == 2 && a[0].tag == 1 &&
         (fz->exp.msg.tag == 0 ? a[1].tag == 0 : msg_matches(&a[1], fz->exp.level, &fz->exp.msg));
    break;
  }
  if (!ok) {
    fz->mismatches++;
    if (!fz->first[0]) {
      char b1[400], b2[400];
      snprintf(fz->first, sizeof(fz->first), "case %ld, reply \"%s\", expected kind %d, got %d values, second \"%s\"",
               fz->served, esc(fz->cur, fz->curlen, b1, sizeof(b1)), fz->exp.kind, n,
               n > 1 && a[1].tag == 4 ? esc(a[1].s, a[1].len, b2, sizeof(b2)) : "-");
    }
  }
  reply_one(rep, tv_bool(0));
  return CM_HOST_OK;
}

static void test_reply_fuzz(long n_random, long n_mutated)
{
  host h;
  outcome o;
  char b[600];
  double t0 = now_s();
  fuzz *fz = (fuzz *)xmalloc(sizeof(fuzz));
  memset(fz, 0, sizeof(*fz));
  fz->rs = UINT64_C(0x5eed0002);
  fz->n_random = n_random;
  fz->n_mutated = n_mutated;
  host_init(&h);
  h.fz = fz;
  run(&h, "local raw, check = t.raw, t.check\nrepeat until check(pcall(raw))\nerror('fuzz finished', 0)", &o);
  check(o.st == CM_ST_ERROR && head_is(&o, "fuzz finished") && fz->done && fz->mismatches == 0 && h.bad_req == 0 &&
        fz->got_invalid > 0 && fz->got_values > 0 && fz->got_error > 0, "7 reply fuzz",
        "%ld random + %ld mutated valid replies: %ld corrupt, %ld values, %ld errors, %ld mismatches, %ld bad requests "
        "(%.1f s); end \"%s\"%s%s", n_random, n_mutated, fz->got_invalid, fz->got_values, fz->got_error,
        fz->mismatches, h.bad_req, now_s() - t0, show(&o, b, sizeof(b)), fz->first[0] ? "; first mismatch: " : "",
        fz->first);
  out_free(&o);
  host_done(&h);
  free(fz);
}

/* -- 8. Out of memory ------------------------------------------------------------------- */

static void test_oom(void)
{
  host h;
  outcome o;
  cm_machine *m;
  char b[600], first[800];
  int st1, st2;
  long n, allocs;
  size_t base_used, load_used, lim;
  long loaded = 0, nomem = 0, other = 0;
  static const char OOM_BIOS[] =
    "local sizes = {10, 300, 1000, 5000, 70000, 1048576}\n"
    "for _, n in ipairs(sizes) do\n"
    "  local s = string.rep('a', n)\n"
    "  if t.echo(s) ~= s then error('echo mismatch at ' .. n, 0) end\n"
    "end\n"
    "error('done', 0)";
  static const char CHURN_BIOS[] =
    "local d1 = t.used()\n"
    "for i = 1, 400 do local s = string.rep('x', 100000 + i) end\n"
    "error('survived ' .. d1 .. ' ' .. t.used(), 0)";

  host_init(&h);
  /* Cap 4 MiB: string.rep fails, and the machine is still usable. */
  m = cm_new((size_t)4 << 20, KEY);
  h.m = m;
  out_init(&o);
  load_z(m, "local ok, e = pcall(string.rep, 'x', 8 * 1024 * 1024)\n"
            "term.write(tostring(ok) .. ' ' .. tostring(e))\n"
            "coroutine.yield()\n"
            "local s = {}\nfor i = 1, 1000 do s[i] = tostring(i) end\n"
            "error('alive ' .. #s, 0)");
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  acct_note(m, "after a refused string.rep");
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  acct_note(m, "after the run under a 4 MiB cap");
  out_msg(&o, m);
  check(st1 == CM_ST_YIELD && strcmp(h.log, "false not enough memory") == 0 && st2 == CM_ST_ERROR &&
        head_is(&o, "alive 1000"), "8 oom: cap 4 MiB, string.rep fails and the machine goes on",
        "%d \"%s\", %d \"%s\"", st1, h.log, st2, show(&o, b, sizeof(b)));
  cm_free(m);
  out_free(&o);
  expect("8 oom: a 100 MiB string.rep under the 64 MiB cap", &h,
         "local ok, e = pcall(string.rep, 'x', 100 * 1024 * 1024)\n"
         "error(tostring(ok) .. ' ' .. tostring(e) .. ' ' .. t.echo('alive'), 0)", CM_ST_ERROR,
         "false not enough memory alive");
  /* Frees count: 40 MB of garbage strings pass through a 4 MiB cap, and in the middle of the run the cap still
  ** counts what LuaJIT counts (t.used() is the difference).
  */
  run_len(&h, (size_t)4 << 20, CHURN_BIOS, sizeof(CHURN_BIOS) - 1, &o);
  check(o.st == CM_ST_ERROR && head_is(&o, "survived 0 0"),
        "8 oom: garbage far beyond a 4 MiB cap is freed and counted",
        "status %d, \"%s\"", o.st, show(&o, b, sizeof(b)));
  out_free(&o);

  /* A cap so low that cm_load fails; then every cap from 0 to past the load size: 8-byte steps up to 4 KiB above
  ** what a load needs, then 256-byte steps for another 64 KiB (the G1 bios then runs under the cap too).
  */
  m = cm_new(0, KEY);
  out_init(&o);
  o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"return", 6);
  out_msg(&o, m);
  check(o.load_st == CM_ST_ERROR && msg_is(&o, "not enough memory") && o.tb == SIZE_MAX, "8 oom: cap 0, cm_load fails",
        "%d \"%s\"", o.load_st, show(&o, b, sizeof(b)));
  cm_free(m);
  m = cm_new(LIMIT, KEY);
  base_used = cm_test_used(m);
  cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)G1_BIOS, sizeof(G1_BIOS) - 1);
  load_used = cm_test_used(m);
  cm_free(m);
  for (lim = 0; lim <= load_used + 65536; lim += lim < load_used + 4096 ? 8 : 256) {
    m = cm_new(lim, KEY);
    h.m = m;
    o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)G1_BIOS, sizeof(G1_BIOS) - 1);
    out_msg(&o, m);
    acct_note(m, "after cm_load under a low cap");
    if (o.load_st == CM_ST_OK) {
      o.st = cm_resume(m, host_call, &h, NULL, 0);
      out_msg(&o, m);
      acct_note(m, "after cm_resume under a low cap");
      if (o.st == CM_ST_ERROR && (msg_is(&o, G1_MSG) || head_is(&o, "not enough memory"))) loaded++;
      else other++;
    } else if (o.load_st == CM_ST_ERROR && msg_is(&o, "not enough memory")) {
      nomem++;
    } else {
      other++;
    }
    if (cm_free(m) != CM_ST_OK) other++;
  }
  check(other == 0 && loaded > 0 && nomem > 0, "8 oom: every cap up to the load size",
        "load needs about %lu bytes (state %lu): %ld caps loaded, %ld not enough memory, %ld other",
        (unsigned long)(load_used - base_used), (unsigned long)base_used, loaded, nomem, other);
  out_free(&o);

  /* cm_test_fail_after(n) for every n: cm_new's calloc and each growth of the request buffer. */
  cm_test_fail_after(-1);
  run(&h, OOM_BIOS, &o);
  allocs = cm_test_fail_after(-1);
  check(o.st == CM_ST_ERROR && head_is(&o, "done") && allocs >= 6, "8 oom: the buffer-growth scenario runs",
        "%ld allocations, \"%s\"", allocs, show(&o, b, sizeof(b)));
  out_free(&o);
  other = 0;
  first[0] = '\0';
  for (n = 0; n <= allocs + 1; n++) {
    int good;
    cm_test_fail_after(n);
    run(&h, OOM_BIOS, &o);
    cm_test_fail_after(-1);
    if (n == 0) good = o.load_st == -1;   /* cm_new returned NULL */
    else if (n < allocs) good = o.st == CM_ST_ERROR && head_is(&o, "not enough memory") &&
                                tb_has(&o, "in field 'echo'") && o.free_st == CM_ST_OK;
    else good = o.st == CM_ST_ERROR && head_is(&o, "done") && o.free_st == CM_ST_OK;
    if (!good) {
      other++;
      if (!first[0]) snprintf(first, sizeof(first), "; first bad: n %ld, load %d, resume %d, \"%s\"", n, o.load_st,
                              o.st, o.msg ? show(&o, b, sizeof(b)) : "");
    }
    out_free(&o);
  }
  check(other == 0, "8 oom: cm_test_fail_after(n) for every n", "n = 0..%ld, %ld bad%s", allocs + 1, other, first);
  host_done(&h);
}

/* -- 9. Re-entrancy ------------------------------------------------------------------------ */

typedef struct busy_run { cm_machine *m; host *h; int st; } busy_run;
static void busy_thread(void *p) { busy_run *r = (busy_run *)p; r->st = cm_resume(r->m, host_call, r->h, NULL, 0); }

/* The hammer: refused calls from a second thread while the owner renders its error message. Each round starts with
** the gate closed. The bios calls t.block(), which waits for the gate while the owner holds the busy flag. The
** hammer waits until the owner is blocked there, makes 1,000 rounds of three refused calls, then opens the gate and
** goes on: the owner leaves t.block() and renders its error and traceback while the hammer calls (on a host with 2
** or more CPUs), until the owner's leave hook stops the hammer. Every call must be refused with CM_ST_BUSY: the
** hammer calls only while the owner holds the flag (it starts once the owner is blocked, and the hook waits for it
** to stop before the owner releases the flag), so it never owns the machine.
*/
typedef struct hammer { cm_machine *m; host *h; int stop, done; long refused, other, at_leave; } hammer;

static void hammer_thread(void *p)
{
  hammer *x = (hammer *)p;
  double t0 = now_s();
  long n = 0;
  while (!__atomic_load_n(&x->h->blocked, __ATOMIC_SEQ_CST) && now_s() - t0 < 20) sleep_ms(1);
  if (!__atomic_load_n(&x->h->blocked, __ATOMIC_SEQ_CST)) {   /* the owner never got there: no cm_* call */
    __atomic_store_n(&x->h->gate, 1, __ATOMIC_SEQ_CST);        /* so that a late owner does not wait */
    __atomic_store_n(&x->done, 1, __ATOMIC_SEQ_CST);
    return;
  }
  while (!__atomic_load_n(&x->stop, __ATOMIC_SEQ_CST)) {
    int a = cm_resume(x->m, host_call, x->h, NULL, 0);
    int b = cm_load(x->m, g_spec.data, g_spec.len, (const unsigned char *)"", 0);
    int c = cm_free(x->m);
    if (a == CM_ST_BUSY && b == CM_ST_BUSY && c == CM_ST_BUSY) __atomic_add_fetch(&x->refused, 3, __ATOMIC_SEQ_CST);
    else __atomic_add_fetch(&x->other, 1, __ATOMIC_SEQ_CST);
    if (++n == 1000) __atomic_store_n(&x->h->gate, 1, __ATOMIC_SEQ_CST);   /* the owner goes on and renders */
  }
  __atomic_store_n(&x->done, 1, __ATOMIC_SEQ_CST);
}

/* The owner's leave hook (cm_test_on_leave): its message is written. It lets the hammer make 3,000 more refused
** calls (at most 5 s), then stops it and waits until it has stopped. A hammer that does not stop within 60 s would
** own the machine next, so the test ends the process then.
*/
static void hammer_leave(void *p)
{
  hammer *x = (hammer *)p;
  long base = __atomic_load_n(&x->refused, __ATOMIC_SEQ_CST);
  double t0 = now_s();
  x->at_leave = base;
  while (__atomic_load_n(&x->refused, __ATOMIC_SEQ_CST) < base + 3000 &&
         __atomic_load_n(&x->other, __ATOMIC_SEQ_CST) == 0 && !__atomic_load_n(&x->done, __ATOMIC_SEQ_CST) &&
         now_s() - t0 < 5)
    sleep_ms(1);
  __atomic_store_n(&x->stop, 1, __ATOMIC_SEQ_CST);
  t0 = now_s();
  while (!__atomic_load_n(&x->done, __ATOMIC_SEQ_CST) && now_s() - t0 < 60) sleep_ms(1);
  if (!__atomic_load_n(&x->done, __ATOMIC_SEQ_CST)) {
    fprintf(stderr, "machine-test: the hammer thread did not stop in 60 s\n");
    abort();
  }
}

static void test_reentry(void)
{
  host h;
  outcome o;
  cm_machine *m;
  char b[600];
  int st1, st2, i;
  thr_box box;
  thr_t th;
  busy_run br;

  host_init(&h);
  m = cm_new(LIMIT, KEY);
  h.m = m;
  out_init(&o);
  load_z(m, "local a, b, c, d = t.reenter()\ncoroutine.yield()\nerror(a .. '|' .. b .. '|' .. c .. '|' .. d, 0)");
  st1 = cm_resume(m, host_call, &h, NULL, 0);
  acct_note(m, "after the re-entrant calls");
  out_msg(&o, m);
  /* The host reads the message after its refused cm_resume, cm_load and cm_free (white box, see h_reenter): it
  ** must still be the one cm_load left (empty).
  */
  check(st1 == CM_ST_YIELD && h.re_resume == CM_ST_BUSY && h.re_event == CM_ST_BUSY && h.re_msglen == 0 &&
        h.re_load == CM_ST_BUSY && h.re_free == CM_ST_BUSY,
        "9 re-entrancy (and 11j): cm_resume (also with an event), cm_load and cm_free from the host get CM_ST_BUSY "
        "and leave the message alone",
        "outer %d; inner resume %d, with an event %d \"%.*s\", load %d, free %d", st1, h.re_resume, h.re_event,
        (int)h.re_msglen, h.re_msg, h.re_load, h.re_free);
  check(o.len == 0 && o.tb == SIZE_MAX, "9 re-entrancy: the owner's YIELD gives its own (empty) message",
        "\"%s\"", show(&o, b, sizeof(b)));
  st2 = cm_resume(m, host_call, &h, NULL, 0);
  out_msg(&o, m);
  check(st2 == CM_ST_ERROR && head_is(&o, "5||5|5"),
        "9 re-entrancy: the machine was not freed or changed",
        "%d \"%s\"", st2, show(&o, b, sizeof(b)));
  check(cm_free(m) == CM_ST_OK, "9 re-entrancy: freed afterwards", NULL);
  out_free(&o);

  /* A second thread while the first is in a host call. */
  m = cm_new(LIMIT, KEY);
  h.m = m;
  h.gate = 0; h.blocked = 0;
  load_z(m, "t.block()\ncoroutine.yield()\nerror('end', 0)");
  br.m = m; br.h = &h; br.st = -1;
  box.fn = busy_thread; box.arg = &br;
  if (!thr_start(&th, &box)) {
    check(0, "9 re-entrancy: second thread", "cannot start a thread");
  } else {
    int fr, rs, ld;
    double t0 = now_s();
    while (!__atomic_load_n(&h.blocked, __ATOMIC_SEQ_CST) && now_s() - t0 < 10) sleep_ms(1);
    if (!__atomic_load_n(&h.blocked, __ATOMIC_SEQ_CST)) {   /* the owner never got there: no cm_* call before join */
      __atomic_store_n(&h.gate, 1, __ATOMIC_SEQ_CST);
      thr_join(th);
      check(0, "9 re-entrancy: cm_free, cm_resume and cm_load from another thread while busy",
            "the owner never reached t.block() (owner %d)", br.st);
      cm_free(m);
    } else {
      fr = cm_free(m);
      rs = cm_resume(m, host_call, &h, NULL, 0);
      ld = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)"", 0);
      __atomic_store_n(&h.gate, 1, __ATOMIC_SEQ_CST);
      thr_join(th);
      check(fr == CM_ST_BUSY && rs == CM_ST_BUSY && ld == CM_ST_BUSY && br.st == CM_ST_YIELD,
            "9 re-entrancy: cm_free, cm_resume and cm_load from another thread while busy",
            "free %d, resume %d, load %d; owner %d", fr, rs, ld, br.st);
      st1 = cm_resume(m, host_call, &h, NULL, 0);
      out_msg(&o, m);
      check(st1 == CM_ST_ERROR && head_is(&o, "end") && cm_free(m) == CM_ST_OK,
            "9 re-entrancy: the machine works and frees afterwards", "%d \"%s\"", st1, show(&o, b, sizeof(b)));
    }
  }
  out_free(&o);

  /* Refused calls from another thread while the owner renders a 60,000-byte error and its traceback (see
  ** hammer_thread), 10 rounds. Before S1 step 7, each refused cm_resume and cm_load wrote "machine is busy" into
  ** the message the owner was writing.
  */
  {
    static const char race_bios[] =
      "t.block()\n"
      "local function f(n) if n == 0 then error(string.rep('e', 60000), 0) end return (f(n - 1)) end\n"
      "f(30)";
    static const char tb_head[] = "\nstack traceback:\n\t[C]: in function 'error'";
    static const char tb_tail[] = "in main chunk";
    hammer x;
    long refused = 0, other = 0, before = 0;
    int rounds = 0, good = 0;
    char first[200] = "";
    for (i = 0; i < 10; i++) {
      size_t k;
      int ok, st;
      m = cm_new(LIMIT, KEY);
      h.m = m;
      h.gate = 0; h.blocked = 0;   /* the hammer opens the gate (hammer_thread) */
      load_z(m, race_bios);
      memset(&x, 0, sizeof(x));
      x.m = m; x.h = &h;
      box.fn = hammer_thread; box.arg = &x;
      if (!thr_start(&th, &box)) {
        cm_free(m);
        break;
      }
      cm_test_on_leave(m, hammer_leave, &x);
      st = cm_resume(m, host_call, &h, NULL, 0);
      cm_test_on_leave(m, NULL, NULL);
      thr_join(th);
      rounds++;
      refused += x.refused;
      other += x.other;
      before += x.at_leave;
      out_msg(&o, m);
      /* at_leave: the refused calls made before the owner's message was complete; 3,000 come before the gate opens */
      ok = st == CM_ST_ERROR && o.len > 60000 + sizeof(tb_head) && o.tb == 60000 && x.other == 0 &&
           x.at_leave >= 3000 && x.refused > x.at_leave;
      for (k = 0; ok && k < 60000; k++) ok = o.msg[k] == 'e';
      ok = ok && memcmp(o.msg + 60000, tb_head, sizeof(tb_head) - 1) == 0 &&
           memcmp(o.msg + o.len - (sizeof(tb_tail) - 1), tb_tail, sizeof(tb_tail) - 1) == 0;
      if (ok) good++;
      else if (!first[0])
        snprintf(first, sizeof(first), "; round %d: status %d, %lu bytes, tb %ld, hammer %ld refused (%ld before "
                 "the message was complete), %ld other", i, st, (unsigned long)o.len,
                 o.tb == SIZE_MAX ? -1L : (long)o.tb, x.refused, x.at_leave, x.other);
      out_free(&o);
      if (cm_free(m) != CM_ST_OK) other++;
    }
    check(rounds == 10 && good == 10 && other == 0,
          "9 re-entrancy: refused calls from another thread while the owner renders its error change nothing",
          "%d of %d rounds intact, %ld refused calls (%ld before the messages were complete), %ld not refused%s",
          good, rounds, refused, before, other, first);
  }
  host_done(&h);
}

/* -- 10. Threads and churn ---------------------------------------------------------------- */

typedef struct handoff { cm_machine *m; host h; int st_load, st1, st2, st_free; } handoff;
static void ho_create(void *p)
{
  handoff *x = (handoff *)p;
  static const char bios[] =
    "local n = 0\nwhile true do\n  n = n + 1\n  term.write('r' .. n)\n  coroutine.yield()\nend";
  x->m = cm_new(LIMIT, KEY);
  x->st_load = x->m ? cm_load(x->m, g_spec.data, g_spec.len, (const unsigned char *)bios, sizeof(bios) - 1) : -1;
}
static void ho_resume(void *p)
{
  handoff *x = (handoff *)p;
  x->h.m = x->m;
  x->st1 = cm_resume(x->m, host_call, &x->h, NULL, 0);
  x->st2 = cm_resume(x->m, host_call, &x->h, NULL, 0);
}
static void ho_free(void *p) { handoff *x = (handoff *)p; x->st_free = cm_free(x->m); }

typedef struct churn { int count, ok, bad; char first[400]; } churn;
static void churn_thread(void *p)
{
  churn *c = (churn *)p;
  int i;
  for (i = 0; i < c->count; i++) {
    host h;
    outcome o;
    host_init(&h);
    run(&h, G1_BIOS, &o);
    if (o.load_st == CM_ST_OK && o.st == CM_ST_ERROR && msg_is(&o, G1_MSG) && o.free_st == CM_ST_OK &&
        strcmp(h.log, "hi") == 0) {
      c->ok++;
    } else {
      c->bad++;
      if (!c->first[0]) {
        char b[300];
        snprintf(c->first, sizeof(c->first), "load %d resume %d free %d \"%s\"", o.load_st, o.st, o.free_st,
                 show(&o, b, sizeof(b)));
      }
    }
    out_free(&o);
    host_done(&h);
  }
}

static void test_threads(void)
{
  handoff x;
  churn c[3];
  thr_box box[3];
  thr_t th[3];
  int i, started = 0, ok = 0, bad = 0;
  double t0, mem0, mem1;

  memset(&x, 0, sizeof(x));
  host_init(&x.h);
  if (!on_thread(ho_create, &x) || !on_thread(ho_resume, &x) || !on_thread(ho_free, &x)) {
    check(0, "10 threads: new, resume and free on three threads", "cannot start a thread");
  } else {
    check(x.st_load == CM_ST_OK && x.st1 == CM_ST_YIELD && x.st2 == CM_ST_YIELD && strcmp(x.h.log, "r1r2") == 0 &&
          x.st_free == CM_ST_OK, "10 threads: new, resume and free on three threads",
          "load %d, resumes %d %d, log \"%s\", free %d", x.st_load, x.st1, x.st2, x.h.log, x.st_free);
  }
  host_done(&x.h);

  t0 = now_s();
  mem0 = mem_bytes();
  memset(c, 0, sizeof(c));
  c[0].count = 334; c[1].count = 333; c[2].count = 333;
  for (i = 0; i < 3; i++) {
    box[i].fn = churn_thread; box[i].arg = &c[i];
    if (thr_start(&th[i], &box[i])) started++;
    else break;
  }
  for (i = 0; i < started; i++) thr_join(th[i]);
  mem1 = mem_bytes();
  for (i = 0; i < 3; i++) { ok += c[i].ok; bad += c[i].bad; }
  check(started == 3 && ok == 1000 && bad == 0, "10 churn: 1,000 machines on three threads at once",
        "%d ok, %d bad (%.1f s)%s%s%s%s", ok, bad, now_s() - t0, c[0].first[0] || c[1].first[0] || c[2].first[0] ?
        "; first bad: " : "", c[0].first, c[1].first, c[2].first);
  /* cm_free gives LuaJIT its own allocator back before lua_close, so that lua_close destroys the state's arena
  ** (M1.md section 3.7 cm_free step 2); without that, each machine leaves its arena behind. ASan's quarantine
  ** keeps freed blocks, so a sanitized build only prints the figures.
  */
#ifdef __SANITIZE_ADDRESS__
  printf("info 10 churn: process memory %.1f MiB before, %.1f MiB after (not checked under ASan)\n",
         mem0 / 1048576.0, mem1 / 1048576.0);
#else
  check(mem0 > 0 && mem1 > 0 && mem1 - mem0 < (double)MEM_GROWTH_MAX, "10 churn: process memory stays flat",
        "%.1f MiB before, %.1f MiB after the 1,000 machines (at most %.0f MiB more)", mem0 / 1048576.0,
        mem1 / 1048576.0, (double)MEM_GROWTH_MAX / 1048576.0);
#endif
}

/* -- 11. Events (S2) -------------------------------------------------------------------------- */

/* An event record (docs/port-1.21.1/S2.md section 4.1): the count and the name; the caller adds the other values. */
static void ev_begin(cm_buf *b, uint32_t n, const char *name)
{
  b->len = 0;
  cb_u32(b, n);
  cb_u8(b, 4);
  cb_strz(b, name);
}
static void ev_nils(cm_buf *b, uint32_t k) { while (k-- > 0) cb_u8(b, 0); }
static void ev_bits(cm_buf *b, uint64_t u) { double d; memcpy(&d, &u, 8); cb_u8(b, 3); cb_f64(b, d); }

/* A well-formed record of len bytes (len >= 9): one value, a name of len - 9 zero bytes. The caller frees it. */
static unsigned char *ev_huge(size_t len)
{
  unsigned char *p = (unsigned char *)xmalloc(len);
  uint32_t s = (uint32_t)(len - 9);
  memset(p, 0, len);
  p[0] = 1;
  p[4] = 4;
  p[5] = (unsigned char)s; p[6] = (unsigned char)(s >> 8); p[7] = (unsigned char)(s >> 16);
  p[8] = (unsigned char)(s >> 24);
  return p;
}

/* cm_resume with the record in b, then the cap check. */
static int ev_resume(host *h, cm_machine *m, const cm_buf *b, const char *when)
{
  int st = cm_resume(m, host_call, h, b->data, b->len);
  acct_note(m, when);
  return st;
}

/* The message, printable. */
static const char *cur_msg(const cm_machine *m, char *buf, size_t cap)
{
  size_t len;
  const unsigned char *p = cm_message(m, &len, NULL);
  return esc(p, len, buf, cap);
}

/* The message is exactly s (wlen bytes) with no traceback. */
static int msg_eq(const cm_machine *m, const void *s, size_t wlen)
{
  size_t len, tb;
  const unsigned char *p = cm_message(m, &len, &tb);
  return tb == SIZE_MAX && len == wlen && (wlen == 0 || memcmp(p, s, wlen) == 0);
}
static int msg_eqz(const cm_machine *m, const char *s) { return msg_eq(m, s, strlen(s)); }

/* The message after a YIELD is the filter record STRING with the wlen bytes of want (no filter: want NULL). */
static int filter_is(const cm_machine *m, const void *want, size_t wlen)
{
  size_t len, tb;
  const unsigned char *p = cm_message(m, &len, &tb);
  if (tb != SIZE_MAX) return 0;
  if (want == NULL) return len == 0;
  return len == 5 + wlen && p[0] == 4 && get_u32(p + 1) == (uint32_t)wlen &&
         (wlen == 0 || memcmp(p + 5, want, wlen) == 0);
}
static int filter_isz(const cm_machine *m, const char *s) { return filter_is(m, s, strlen(s)); }

/* The filter record is STRING and its text starts with prefix. */
static int filter_starts(const cm_machine *m, const char *prefix)
{
  size_t len, tb, n = strlen(prefix);
  const unsigned char *p = cm_message(m, &len, &tb);
  return tb == SIZE_MAX && len >= 5 + n && p[0] == 4 && get_u32(p + 1) == (uint32_t)(len - 5) &&
         memcmp(p + 5, prefix, n) == 0;
}

/* The request that t.take got carries the values of the event record ev, as Lua sees them: same count, same tags,
** NaN equals NaN, -0 differs from 0, strings byte for byte.
*/
static int took_matches(const host *h, const unsigned char *ev, size_t evlen)
{
  const unsigned char *p = h->took.data, *q = ev;
  size_t pl = h->took.len, ql = evlen;
  uint32_t n, i;
  tval a, b;
  if (pl < 4 || ql < 4 || get_u32(p) != get_u32(q)) return 0;
  n = get_u32(p);
  p += 4; pl -= 4; q += 4; ql -= 4;
  for (i = 0; i < n; i++)
    if (!tv_read(&p, &pl, &a) || !tv_read(&q, &ql, &b) || !tv_equal(&a, &b)) return 0;
  return pl == 0 && ql == 0;
}

/* The bios coroutine's stack: its size in slots and the free slots above its top (lj_obj.h), found in the
** registry (the only thread there). Between calls only.
*/
typedef struct costack { int found; MSize size; ptrdiff_t avail; } costack;
static int costack_body(lua_State *L)
{
  costack *c = (costack *)lua_touserdata(L, 1);
  c->found = 0;
  lua_pushnil(L);
  while (lua_next(L, LUA_REGISTRYINDEX)) {
    if (lua_type(L, -1) == LUA_TTHREAD) {
      lua_State *co = lua_tothread(L, -1);
      c->found++;
      c->size = co->stacksize;
      c->avail = mref(co->maxstack, TValue) - co->top;
    }
    lua_pop(L, 1);
  }
  return 0;
}
static int co_stack(cm_machine *m, costack *c)
{
  memset(c, 0, sizeof(*c));
  return lua_cpcall((lua_State *)cm_test_state(m), costack_body, c) == 0 && c->found == 1;
}

/* The bios of most event tests: each event's values go to t.take, and the next yield's filter reports them as
** "<count>|<wire tags>|<positions of NaN numbers>". The first resume's values are the main chunk's "...".
*/
static const char EV_BIOS[] =
  "local function got(...)\n"
  "  t.take(...)\n"
  "  local nan = ''\n"
  "  for i = 1, select('#', ...) do\n"
  "    local v = select(i, ...)\n"
  "    if type(v) == 'number' and v ~= v then nan = nan .. i .. ' ' end\n"
  "  end\n"
  "  return select('#', ...) .. '|' .. t.argc(...) .. '|' .. nan\n"
  "end\n"
  "local r = got(...)\n"
  "while true do r = got(coroutine.yield(r)) end";

/* A new machine with EV_BIOS loaded. With first set, it is resumed once without an event (SUSPENDED then). */
static cm_machine *ev_machine(host *h, int first, int *ok)
{
  cm_machine *m = cm_new(LIMIT, KEY);
  int st;
  h->m = m;
  *ok = m != NULL && load_z(m, EV_BIOS) == CM_ST_OK;
  if (*ok && first) {
    st = cm_resume(m, host_call, h, NULL, 0);
    acct_note(m, "after the first resume of EV_BIOS");
    *ok = st == CM_ST_YIELD && filter_isz(m, "0||");
  }
  return m;
}

static void test_events(void)
{
  static const uint64_t nans[6] = {
    UINT64_C(0x7FF8000000000000), UINT64_C(0xFFF8000000000000), UINT64_C(0x7FF0000000000001),
    UINT64_C(0xFFFA000000000000), UINT64_C(0xFFFD800000001234), UINT64_C(0xFFFFFFFFFFFFFFFF)
  };
  host h;
  cm_buf ev = {0}, ok_ev = {0};
  cm_machine *m;
  char b[600];
  int i, st, ok, top, ret, before, after, t0;
  size_t u0;
  costack c;

  host_init(&h);
  ev_begin(&ok_ev, 1, "ok");

  /* 11a: every value kind after a YIELD, in order, with the same count. */
  m = ev_machine(&h, 1, &ok);
  ev_begin(&ev, 13, "ev");
  cb_u8(&ev, 0); cb_u8(&ev, 1); cb_u8(&ev, 2);
  ev_bits(&ev, UINT64_C(0x3FF8000000000000));   /* 1.5 */
  ev_bits(&ev, UINT64_C(0x8000000000000000));   /* -0.0 */
  for (i = 0; i < 6; i++) ev_bits(&ev, nans[i]);
  cb_u8(&ev, 4); cb_str(&ev, "a\0b\xff", 4);
  st = ev_resume(&h, m, &ev, "after 11a");
  top = cm_test_cotop_resume(m);
  check(ok && st == CM_ST_YIELD && took_matches(&h, ev.data, ev.len) &&
        filter_isz(m, "13|4 0 1 2 3 3 3 3 3 3 3 3 4|7 8 9 10 11 12 ") && top == 0,
        "11a events: nil, booleans, numbers (-0, six NaN patterns) and a string with NUL and 0xFF arrive in order",
        "setup %d, status %d, values %s, filter \"%s\", lua_gettop(co) when the resume started %d (want 0)", ok, st,
        took_matches(&h, ev.data, ev.len) ? "equal" : "differ", cur_msg(m, b, sizeof(b)), top);
  cm_free(m);

  /* 11b: on the first resume the values become the main chunk's "...". */
  m = ev_machine(&h, 0, &ok);
  ev_begin(&ev, 3, "first");
  ev_bits(&ev, UINT64_C(0x4000000000000000));   /* 2 */
  cb_u8(&ev, 4); cb_strz(&ev, "x");
  st = ev_resume(&h, m, &ev, "after 11b");
  top = cm_test_cotop_resume(m);
  check(ok && st == CM_ST_YIELD && took_matches(&h, ev.data, ev.len) && filter_isz(m, "3|4 3 4|") && top == 1,
        "11b events: a first-resume event becomes the main chunk's ...",
        "setup %d, status %d, filter \"%s\", lua_gettop(co) when the resume started %d (want 1)", ok, st,
        cur_msg(m, b, sizeof(b)), top);
  cm_free(m);

  /* 11c: the bounds of F23. After a YIELD, CM_EVENT_MAX values arrive and one more is refused before any Lua call;
  ** on the first resume, the bios function is on co, so the bound is one less.
  */
  m = ev_machine(&h, 1, &ok);
  ev_begin(&ev, CM_EVENT_MAX, "big");
  ev_nils(&ev, CM_EVENT_MAX - 2);
  cb_u8(&ev, 4); cb_strz(&ev, "last");
  st = ev_resume(&h, m, &ev, "after 11c 7,999");
  check(ok && st == CM_ST_YIELD && took_matches(&h, ev.data, ev.len) && filter_starts(m, "7999|"),
        "11c events: 7,999 values after a YIELD arrive", "setup %d, status %d, filter \"%.40s\"", ok, st,
        cur_msg(m, b, sizeof(b)));
  ev_begin(&ev, CM_EVENT_MAX + 1, "big");
  ev_nils(&ev, CM_EVENT_MAX);
  h.takes = 0;
  u0 = cm_test_used(m);   /* a Lua call would allocate (lua_cpcall's closure): I10 refuses before any */
  t0 = cm_test_cotop_resume(m);
  st = ev_resume(&h, m, &ev, "after 11c 8,000");
  check(st == CM_ST_INTERNAL && msg_eqz(m, "event has too many values") && h.takes == 0 && cm_test_used(m) == u0 &&
        cm_test_cotop_resume(m) == t0,
        "11c events: 8,000 values after a YIELD are refused before any Lua call",
        "status %d \"%s\", %ld takes, cap count %lu -> %lu, lua_gettop(co) hook %d -> %d", st,
        cur_msg(m, b, sizeof(b)), h.takes, (unsigned long)u0, (unsigned long)cm_test_used(m), t0,
        cm_test_cotop_resume(m));
  st = ev_resume(&h, m, &ok_ev, "after 11c refusal");
  check(st == CM_ST_YIELD && took_matches(&h, ok_ev.data, ok_ev.len) && filter_isz(m, "1|4|"),
        "11c events: after the refusal the machine is unchanged (I10)", "status %d \"%s\"", st,
        cur_msg(m, b, sizeof(b)));
  cm_free(m);

  m = ev_machine(&h, 0, &ok);
  ev_begin(&ev, CM_EVENT_MAX, "big");
  ev_nils(&ev, CM_EVENT_MAX - 1);
  h.takes = 0;
  u0 = cm_test_used(m);
  st = ev_resume(&h, m, &ev, "after 11c first 7,999");
  check(ok && st == CM_ST_INTERNAL && msg_eqz(m, "event has too many values") && h.takes == 0 &&
        cm_test_used(m) == u0 && cm_test_cotop_resume(m) == -1,
        "11c events: 7,999 values on the first resume are refused before any Lua call",
        "setup %d, status %d \"%s\", cap count %lu -> %lu, lua_gettop(co) hook %d (want -1: resume_body never ran)",
        ok, st, cur_msg(m, b, sizeof(b)), (unsigned long)u0, (unsigned long)cm_test_used(m),
        cm_test_cotop_resume(m));
  ev_begin(&ev, CM_EVENT_MAX - 1, "big");
  ev_nils(&ev, CM_EVENT_MAX - 3);
  cb_u8(&ev, 4); cb_strz(&ev, "last");
  st = ev_resume(&h, m, &ev, "after 11c first 7,998");
  check(st == CM_ST_YIELD && took_matches(&h, ev.data, ev.len) && filter_starts(m, "7998|"),
        "11c events: then 7,998 values on the first resume arrive", "status %d, filter \"%.40s\"", st,
        cur_msg(m, b, sizeof(b)));
  cm_free(m);

  /* 11d: malformed records are refused before any Lua call and change nothing. */
  {
    static const struct { const char *name; const char *bytes; size_t len; } bad[] = {
      {"n 0", "\x00\x00\x00\x00", 4},
      {"n 7, 6 bytes left", "\x07\x00\x00\x00\x04\x01\x00\x00\x00" "a", 10},
      {"n 0xFFFFFFFF", "\xff\xff\xff\xff\x04\x01\x00\x00\x00" "a", 10},
      {"tag 05", "\x02\x00\x00\x00\x04\x01\x00\x00\x00" "a\x05", 11},
      {"first value NIL", "\x01\x00\x00\x00\x00", 5},
      {"first value NUMBER", "\x01\x00\x00\x00\x03\x00\x00\x00\x00\x00\x00\xf0\x3f", 13},
      {"one trailing byte", "\x01\x00\x00\x00\x04\x01\x00\x00\x00" "a\x00", 11},
      {"string length past the end", "\x01\x00\x00\x00\x04\x05\x00\x00\x00" "a", 10},
      {"3 bytes", "\x01\x02\x03", 3},
    };
    int good = 0, total = 0;
    char first[700] = "";
    unsigned char *huge;
    m = ev_machine(&h, 1, &ok);
    for (i = -3; i < (int)(sizeof(bad) / sizeof(bad[0])); i++) {
      const char *name;
      int st2;
      h.takes = 0;
      u0 = cm_test_used(m);
      if (i == -3) { name = "NULL with length 1"; st = cm_resume(m, host_call, &h, NULL, 1); }
      else if (i == -2) { name = "length 0"; st = cm_resume(m, host_call, &h, (const unsigned char *)"", 0); }
      else if (i == -1) {   /* well-formed: only the size check refuses it */
        name = "a well-formed record of CM_WIRE_MAX + 1 bytes";
        huge = ev_huge((size_t)CM_WIRE_MAX + 1);
        st = cm_resume(m, host_call, &h, huge, (size_t)CM_WIRE_MAX + 1);
        free(huge);
      } else {
        name = bad[i].name;
        st = cm_resume(m, host_call, &h, (const unsigned char *)bad[i].bytes, bad[i].len);
      }
      acct_note(m, "after an 11d refusal");
      total++;
      ok = st == CM_ST_INTERNAL && msg_eqz(m, "corrupt event") && h.takes == 0 && cm_test_used(m) == u0;
      st2 = ev_resume(&h, m, &ok_ev, "after 11d");
      ok = ok && st2 == CM_ST_YIELD && h.takes == 1 && took_matches(&h, ok_ev.data, ok_ev.len) &&
           filter_isz(m, "1|4|");
      if (ok) good++;
      else if (!first[0]) snprintf(first, sizeof(first), "; first bad: %s: status %d, then %d \"%s\"", name, st, st2,
                                   cur_msg(m, b, sizeof(b)));
    }
    check(good == total, "11d events: malformed records give INTERNAL \"corrupt event\" before any Lua call and "
          "change nothing", "%d of %d cases%s", good, total, first);
    /* Control: the same well-formed form at exactly CM_WIRE_MAX bytes arrives. */
    huge = ev_huge(CM_WIRE_MAX);
    st = cm_resume(m, host_call, &h, huge, CM_WIRE_MAX);
    acct_note(m, "after the 11d control");
    check(st == CM_ST_YIELD && took_matches(&h, huge, CM_WIRE_MAX) && filter_isz(m, "1|4|"),
          "11d events: control: a record of exactly CM_WIRE_MAX bytes arrives", "status %d \"%.60s\"", st,
          cur_msg(m, b, sizeof(b)));
    free(huge);
    cm_free(m);
  }

  /* 11e: the filter record of each kind of first yielded value. */
  {
    /* Each no-filter case comes right after a YIELD with a filter, so a filter left over would fail it. */
    static const char bios[] =
      "coroutine.yield('abc')\n"
      "coroutine.yield()\n"
      "coroutine.yield('')\n"
      "coroutine.yield(nil, 'x')\n"
      "coroutine.yield('a', 'b', 'c')\n"
      "coroutine.yield(true)\n"
      "coroutine.yield(5)\n"
      "coroutine.yield({})\n"
      "coroutine.yield(0.1 + 0.2)\n"
      "coroutine.yield(type)\n"
      "coroutine.yield(1e14)\n"
      "coroutine.yield(1e15)\n"
      "coroutine.yield(2^53)\n"
      "local nz = -0.0\n"
      "if 1 / nz ~= -1 / 0 then error('no negative zero', 0) end\n"
      "coroutine.yield(nz)\n"
      "coroutine.yield(0/0)\n"
      "coroutine.yield(1/0)\n"
      "coroutine.yield(-1/0)\n"
      "coroutine.yield(391.786041259765625)\n"
      "coroutine.yield(string.rep('x', 65531))\n"
      "coroutine.yield(string.rep('y', 65532))\n"
      "error('end', 0)";
    static const char *const want[] = {
      "abc", NULL, "", NULL, "a", NULL, "5", NULL, "0.30000000000000004", NULL, "100000000000000", "1e+15",
      "9007199254740992", "0", "nan", "inf", "-inf", "391.78604125976563"   /* a 17-digit tie: half up (D34) */
    };
    const int nwant = (int)(sizeof(want) / sizeof(want[0]));
    char *xs = (char *)xmalloc(65532);
    int good = 0, tops = 0;
    char first[700] = "";
    memset(xs, 'x', 65532);
    m = cm_new(LIMIT, KEY);
    h.m = m;
    ok = load_z(m, bios) == CM_ST_OK;
    for (i = 0; ok && i < nwant + 3; i++) {
      int pass;
      st = cm_resume(m, host_call, &h, NULL, 0);
      acct_note(m, "after an 11e resume");
      if (i > 0 && cm_test_cotop_resume(m) == 0) tops++;
      if (i < nwant) {
        pass = st == CM_ST_YIELD && (want[i] ? filter_isz(m, want[i]) : filter_is(m, NULL, 0));
      } else if (i == nwant) {   /* 65,531 bytes: sent whole; the record fills msg */
        pass = st == CM_ST_YIELD && filter_is(m, xs, 65531);
      } else if (i == nwant + 1) {   /* 65,532 bytes: FALSE, only "terminate" passes (D26) */
        pass = st == CM_ST_YIELD && msg_eq(m, "\x01", 1);
      } else {   /* error('end', 0), with its traceback */
        size_t len, tb;
        const unsigned char *p = cm_message(m, &len, &tb);
        pass = st == CM_ST_ERROR && tb == 3 && len > 3 && memcmp(p, "end", 3) == 0;
      }
      if (pass) good++;
      else if (!first[0]) snprintf(first, sizeof(first), "; first bad: yield %d: status %d \"%.200s\"", i + 1, st,
                                   cur_msg(m, b, sizeof(b)));
    }
    check(ok && good == nwant + 3 && tops == nwant + 2,
          "11e events: the filter record of nil, booleans, tables, functions, strings, numbers and an overlong string",
          "load %d, %d of %d yields right, %d of %d resumes found co empty%s", ok, good, nwant + 3, tops, nwant + 2,
          first);
    cm_free(m);
    free(xs);
  }

  /* 11f: a number filter when no memory is left ends the machine (D25); a string needs no memory. */
  {
    static const char *const bios[2] = {"t.capnow()\ncoroutine.yield(12345.5)", "t.capnow()\ncoroutine.yield('s')"};
    int st2;
    for (i = 0; i < 2; i++) {
      m = cm_new(LIMIT, KEY);
      h.m = m;
      ok = load_z(m, bios[i]) == CM_ST_OK;
      lua_gc((lua_State *)cm_test_state(m), LUA_GCCOLLECT, 0);
      st = cm_resume(m, host_call, &h, NULL, 0);
      acct_note(m, "after 11f");
      if (i == 0) {
        int pass = st == CM_ST_ERROR && msg_eqz(m, "not enough memory");
        cur_msg(m, b, sizeof(b));
        st2 = cm_resume(m, host_call, &h, NULL, 0);
        check(ok && pass && st2 == CM_ST_INTERNAL && msg_eqz(m, "machine is dead"),
              "11f events: a number filter with no memory left: ERROR \"not enough memory\", then dead",
              "load %d, status %d \"%s\", then %d", ok, st, b, st2);
      } else {
        check(ok && st == CM_ST_YIELD && filter_isz(m, "s"),
              "11f events: a string filter with no memory left is sent", "load %d, status %d \"%s\"", ok, st,
              cur_msg(m, b, sizeof(b)));
      }
      check(cm_free(m) == CM_ST_OK, i == 0 ? "11f events: freed after the number filter" :
            "11f events: freed after the string filter", NULL);
    }
  }

  /* 11g: the push runs out of memory on L. The growth of co is never reached. */
  m = ev_machine(&h, 1, &ok);
  {
    char *mib = (char *)xmalloc((size_t)1 << 20);
    int st2, nomem;
    memset(mib, 'm', (size_t)1 << 20);
    ev_begin(&ev, 2, "big");
    cb_u8(&ev, 4); cb_str(&ev, mib, (size_t)1 << 20);
    free(mib);
    cm_test_limit(m, cm_test_used(m) + ((size_t)64 << 10));
    st = ev_resume(&h, m, &ev, "after 11g");
    cm_test_grow(m, &ret, &before, &after);
    nomem = msg_eqz(m, "not enough memory");
    cur_msg(m, b, sizeof(b));
    st2 = cm_resume(m, host_call, &h, NULL, 0);
    check(ok && st == CM_ST_ERROR && nomem && ret == -1 && before == -1 && after == -1 && st2 == CM_ST_INTERNAL &&
          msg_eqz(m, "machine is dead"),
          "11g events: the push of a 1 MiB string under a 64 KiB margin: ERROR \"not enough memory\", then dead",
          "setup %d, status %d \"%s\", growth %d %d %d (want -1 -1 -1), then %d", ok, st, b, ret, before, after, st2);
    check(cm_free(m) == CM_ST_OK, "11g events: freed", NULL);
  }

  /* 11h: the growth of co fails (the hook lowers the cap just before it, F19). Control: the same without the hook. */
  for (i = 0; i < 2; i++) {
    int st2 = -1, need, grow_msg;
    m = ev_machine(&h, 1, &ok);
    ev_begin(&ev, 1001, "grow");
    ev_nils(&ev, 1000);
    need = co_stack(m, &c) && c.avail < 1002;
    if (i == 0) cm_test_grow_fail(m, 1);
    st = ev_resume(&h, m, &ev, "after 11h");
    cm_test_grow(m, &ret, &before, &after);
    grow_msg = msg_eqz(m, "CCLuaJIT: cannot grow the bios coroutine stack");
    cur_msg(m, b, sizeof(b));
    if (i == 0) {
      st2 = cm_resume(m, host_call, &h, NULL, 0);
      check(ok && need && st == CM_ST_ERROR && grow_msg && ret == 0 && before == LUA_YIELD && after == 0 &&
            st2 == CM_ST_INTERNAL && msg_eqz(m, "machine is dead"),
            "11h events: the growth of co fails: ERROR, co's status reset, then dead",
            "setup %d, growth needed %d (co: %u slots, %ld free), status %d \"%s\", lua_checkstack %d, status %d -> "
            "%d, then %d", ok, need, (unsigned)c.size, (long)c.avail, st, b, ret, before, after, st2);
    } else {
      check(ok && need && st == CM_ST_YIELD && took_matches(&h, ev.data, ev.len) && ret == 1 &&
            before == LUA_YIELD && after == LUA_YIELD,
            "11h events: control: the same event without the hook arrives", "setup %d, status %d \"%.60s\", "
            "lua_checkstack %d, status %d -> %d", ok, st, b, ret, before, after);
    }
    check(cm_free(m) == CM_ST_OK, i == 0 ? "11h events: freed after the failed growth" : "11h events: control freed",
          NULL);
  }

  /* 11i: the growth of co fails because co would pass the stack limit (F19's second cause), without the hook. The
  ** bios finds the deepest recursion that runs, then yields 5 frames above it, so co's stack is full.
  */
  {
    static const char bios[] =
      "local max, target = 0, nil\n"
      "local function rec(n)\n"
      "  if target == nil then max = n elseif n >= target then return coroutine.yield('deep') end\n"
      "  local r = rec(n + 1)\n"
      "  return r\n"
      "end\n"
      "pcall(rec, 1)\n"
      "target = max - 5\n"
      "rec(1)\n"
      "error('not reached', 0)";
    int st2, need, grow_msg;
    m = cm_new(LIMIT, KEY);
    h.m = m;
    ok = load_z(m, bios) == CM_ST_OK;
    st = ok ? cm_resume(m, host_call, &h, NULL, 0) : -1;
    ok = ok && st == CM_ST_YIELD && filter_isz(m, "deep");
    need = co_stack(m, &c) && c.avail < (ptrdiff_t)CM_EVENT_MAX + 1 &&
           (long)c.size + ((long)CM_EVENT_MAX + 1 - (long)c.avail) >= (long)LUAI_MAXSTACK;
    ev_begin(&ev, CM_EVENT_MAX, "deep");
    ev_nils(&ev, CM_EVENT_MAX - 1);
    st = ev_resume(&h, m, &ev, "after 11i");
    cm_test_grow(m, &ret, &before, &after);
    grow_msg = msg_eqz(m, "CCLuaJIT: cannot grow the bios coroutine stack");
    cur_msg(m, b, sizeof(b));
    st2 = cm_resume(m, host_call, &h, NULL, 0);
    check(ok && need && st == CM_ST_ERROR && grow_msg && ret == 0 && before == LUA_YIELD && after == 0 &&
          st2 == CM_ST_INTERNAL && msg_eqz(m, "machine is dead"),
          "11i events: 7,999 values into a full co (stack limit): ERROR, co's status reset, then dead",
          "setup %d, growth past the limit %d (co: %u slots, %ld free), status %d \"%s\", lua_checkstack %d, "
          "status %d -> %d, then %d", ok, need, (unsigned)c.size, (long)c.avail, st, b, ret, before, after, st2);
    check(cm_free(m) == CM_ST_OK, "11i events: freed", NULL);
  }

  /* 11k: GC pressure: every allocation runs a whole cycle (pause 0, step multiplier 0). */
  {
    lua_State *L;
    int pre;
    double est0;
    m = ev_machine(&h, 1, &ok);
    L = (lua_State *)cm_test_state(m);
    lua_gc(L, LUA_GCSETPAUSE, 0);
    lua_gc(L, LUA_GCSETSTEPMUL, 0);
    lua_gc(L, LUA_GCCOLLECT, 0);   /* the new pause takes effect when a cycle ends: the threshold becomes 0 */
    pre = G(L)->gc.threshold == 0;
    est0 = (double)G(L)->gc.estimate;
    ev_begin(&ev, 100, "gc-name");
    for (i = 1; i < 100; i++) {
      char s[32];
      snprintf(s, sizeof(s), "gc-%03d-%d", i, i * 7919);
      cb_u8(&ev, 4); cb_strz(&ev, s);
    }
    st = ev_resume(&h, m, &ev, "after 11k strings");
    check(ok && pre && (double)G(L)->gc.estimate != est0 && st == CM_ST_YIELD &&
          took_matches(&h, ev.data, ev.len) && filter_starts(m, "100|"),
          "11k events: 100 distinct strings arrive intact when every GC check runs a whole cycle",
          "setup %d, threshold 0 before %d, GC estimate %.0f -> %.0f (a cycle ran), status %d, filter \"%.40s\"", ok,
          pre, est0, (double)G(L)->gc.estimate, st, cur_msg(m, b, sizeof(b)));
    cm_free(m);
  }
  {
    lua_State *L;
    int cp, wtype = -2;
    m = cm_new(LIMIT, KEY);
    h.m = m;
    ok = load_z(m, "w = setmetatable({(coroutine.running())}, {__mode = 'v'})\nunref()\ncoroutine.yield(12345.5)\n"
                   "error('x', 0)") == CM_ST_OK;
    L = (lua_State *)cm_test_state(m);
    cp = lua_cpcall(L, unref_setup_body, NULL);
    lua_gc(L, LUA_GCSETPAUSE, 0);
    lua_gc(L, LUA_GCSETSTEPMUL, 0);
    lua_gc(L, LUA_GCCOLLECT, 0);
    st = cm_resume(m, host_call, &h, NULL, 0);
    acct_note(m, "after the 11k number filter");
    if (cp == 0) cp = lua_cpcall(L, weak_body, &wtype);
    check(ok && cp == 0 && st == CM_ST_YIELD && filter_isz(m, "12345.5") && wtype == LUA_TTHREAD,
          "11k events: the bios coroutine stays alive through the number filter's conversion without its registry "
          "reference", "load %d, setup %d, status %d, filter \"%s\", w[1] is %s", ok, cp, st,
          cur_msg(m, b, sizeof(b)),
          wtype == LUA_TTHREAD ? "the coroutine" : wtype == LUA_TNIL ? "nil (collected)" : "?");
    cm_free(m);
  }

  cb_free(&ev);
  cb_free(&ok_ev);
  host_done(&h);
}

/* -- 12. Event fuzz (S2) -------------------------------------------------------------------- */

/* Reference event checker: the oracle of the event fuzz. 0: corrupt; 1: too many values for max; 2: delivered. */
static int ref_event(const unsigned char *d, size_t len, uint32_t max)
{
  const unsigned char *p = d;
  size_t left = len;
  uint32_t n, i;
  tval v;
  if (left < 4) return 0;
  n = get_u32(p);
  p += 4; left -= 4;
  if (n == 0 || n > left) return 0;
  if (!tv_read(&p, &left, &v) || v.tag != 4) return 0;
  for (i = 1; i < n; i++)
    if (!tv_read(&p, &left, &v)) return 0;
  if (left != 0) return 0;
  return n > max ? 1 : 2;
}

/* A seed record: mostly small, with random values; 1 in 32 is a name plus 7,998 or 7,999 NILs. */
static void ev_seed(uint64_t *rs, cm_buf *b)
{
  uint64_t r = rnd(rs) % 64;
  if (r < 2) {
    ev_begin(b, CM_EVENT_MAX + (uint32_t)r, "big");
    ev_nils(b, CM_EVENT_MAX - 1 + (uint32_t)r);
  } else {
    uint32_t n = 1 + (uint32_t)(rnd(rs) % 8), i;
    ev_begin(b, n, rnd(rs) % 2 ? "ev" : "");
    for (i = 1; i < n; i++) gen_tval(rs, b);
  }
}

static void test_event_fuzz(int cases)
{
  uint64_t rs = UINT64_C(0x5eed0003);
  host h;
  cm_buf seed = {0};
  unsigned char *buf = NULL;
  size_t cap = 0;
  cm_machine *m;
  long verdicts[3] = {0, 0, 0}, mismatches = 0;
  char first[900] = "", b[600];
  double t0 = now_s();
  int i, ok, st;

  host_init(&h);
  m = cm_new(LIMIT, KEY);
  h.m = m;
  ok = load_z(m, "while true do t.take(coroutine.yield()) end") == CM_ST_OK &&
       cm_resume(m, host_call, &h, NULL, 0) == CM_ST_YIELD;
  for (i = 0; ok && i < cases; i++) {
    size_t len, used;
    int want, pass;
    long takes;
    ev_seed(&rs, &seed);
    if (seed.len + 64 > cap) {
      cap = seed.len + 64;
      free(buf);
      buf = (unsigned char *)xmalloc(cap);
    }
    memcpy(buf, seed.data, seed.len);
    len = seed.len;
    if (rnd(&rs) % 10 != 0) len = mutate(&rs, buf, len, cap);
    want = ref_event(buf, len, CM_EVENT_MAX);
    takes = h.takes;
    used = cm_test_used(m);   /* a refusal makes no Lua call, so it allocates nothing (I10) */
    st = cm_resume(m, host_call, &h, buf, len);
    acct_note(m, "after an event fuzz case");
    if (want == 0) pass = st == CM_ST_INTERNAL && msg_eqz(m, "corrupt event") && h.takes == takes &&
                          cm_test_used(m) == used;
    else if (want == 1) pass = st == CM_ST_INTERNAL && msg_eqz(m, "event has too many values") && h.takes == takes &&
                               cm_test_used(m) == used;
    else pass = st == CM_ST_YIELD && msg_eq(m, "", 0) && h.takes == takes + 1 && took_matches(&h, buf, len);
    verdicts[want]++;
    if (!pass) {
      mismatches++;
      if (!first[0]) {
        char b1[300];
        snprintf(first, sizeof(first), "; first mismatch: case %d, record \"%s\" (%lu bytes), expected %s, got "
                 "status %d \"%s\"", i, esc(buf, len < 60 ? len : 60, b1, sizeof(b1)), (unsigned long)len,
                 want == 0 ? "corrupt" : want == 1 ? "too many" : "delivered", st, cur_msg(m, b, sizeof(b)));
      }
      if (st != CM_ST_YIELD && st != CM_ST_INTERNAL) break;
    }
  }
  st = cm_resume(m, host_call, &h, NULL, 0);
  check(ok && mismatches == 0 && verdicts[0] > 0 && verdicts[1] > 0 && verdicts[2] > 0 && st == CM_ST_YIELD &&
        cm_free(m) == CM_ST_OK, "12 event fuzz",
        "%d seeded mutations on one machine: %ld corrupt, %ld too many, %ld delivered, %ld mismatches with the "
        "reference checker; then %d (%.1f s)%s", cases, verdicts[0], verdicts[1], verdicts[2], mismatches, st,
        now_s() - t0, first);
  free(buf);
  cb_free(&seed);
  host_done(&h);
}

/* -- 13. Aborts (S6a) ----------------------------------------------------------------------- */

/* The case watchdog (S6a.md section 6.1, F64): when an armed case passes its limit, the watchdog thread prints the
** case and cm_test_abort (a read that races with the hook, for that line only) and ends the process with exit 1. It
** does not wait for the VM thread.
*/
static const char *wd_name;
static cm_machine *wd_m;
static long long wd_until;   /* __atomic: the now_ms() deadline, 0 while no case is armed */
static int wd_started;
static thr_box wd_box;
static thr_t wd_thr;

static void wd_main(void *p)
{
  (void)p;
  for (;;) {
    long long u = __atomic_load_n(&wd_until, __ATOMIC_SEQ_CST);
    if (u != 0 && now_ms() > (double)u) {
      int ab = -1, sd = -1;
      uint32_t rq = 0;
      long hk = -1;
      if (wd_m != NULL) cm_test_abort(wd_m, &ab, &sd, &rq, &hk);
      printf("FAIL %s: the case watchdog fired, cm_resume has not returned: aborting %d, soft_done %d, request "
             "word 0x%x, hook calls %ld\n", wd_name, ab, sd, (unsigned)rq, hk);
      fflush(stdout);
      _Exit(1);
    }
    sleep_ms(10);
  }
}

/* Arms the watchdog for the case name on machine m: s seconds from now. */
static void wd_arm(const char *name, cm_machine *m, double s)
{
  if (!wd_started) {
    wd_box.fn = wd_main;
    wd_box.arg = NULL;
    wd_started = thr_start(&wd_thr, &wd_box);
  }
  wd_name = name;
  wd_m = m;
  __atomic_store_n(&wd_until, (long long)(now_ms() + s * 1000.0), __ATOMIC_SEQ_CST);
}
static void wd_disarm(void) { __atomic_store_n(&wd_until, 0, __ATOMIC_SEQ_CST); }

/* A bios file of 13m or 13s: docs/port-1.21.1/artifacts/s6a/bios/<name>, found from the path of this file
** (machine-test.sh compiles it by its absolute path). The line numbers that the cases expect follow from its exact
** text (S6a.md section 6.1). CR bytes are dropped, so a CRLF checkout gives the same text. NULL if it cannot be
** read; the caller frees it.
*/
static char *bios_file(const char *name, size_t *len)
{
  static const char tail[] = "natives/tests/machine/machine_test.c";
  const char *self = __FILE__;
  size_t n = strlen(self), k = sizeof(tail) - 1, got, i, j;
  char path[1024];
  char *p;
  FILE *f;
  if (n < k || strcmp(self + n - k, tail) != 0) return NULL;
  snprintf(path, sizeof(path), "%.*sdocs/port-1.21.1/artifacts/s6a/bios/%s", (int)(n - k), self, name);
  f = fopen(path, "rb");
  if (f == NULL) return NULL;
  p = (char *)xmalloc(1 << 16);
  got = fread(p, 1, (1 << 16) - 1, f);
  fclose(f);
  for (i = j = 0; i < got; i++)
    if (p[i] != '\r') p[j++] = p[i];
  p[j] = '\0';
  *len = j;
  return p;
}

static const char *st_name(int st)
{
  static const char *const n[] = {"OK", "YIELD", "RETURNED", "ERROR", "INTERNAL", "BUSY", "ABORTED"};
  return st >= 0 && st <= 6 ? n[st] : "-";
}

#define RS CM_RQ_SOFT
#define RH CM_RQ_HARD
#define RC CM_RQ_CLOSE
#define S6_STEPS 4

/* A request: bits, ms after t.gate() call number gate of the resume, or after the resume began (gate 0). */
typedef struct rstep { uint32_t bits; double ms; int gate; } rstep;

/* The requester thread of one cm_resume ("a request after the gate comes from a second thread"). */
typedef struct reqr {
  cm_machine *m;
  host *h;
  const rstep *s;
  int n;
  int soft500;                 /* then SOFT every 500 us from the first gate until the resume returns (13s) */
  double t0;                   /* when the resume began */
  double sent[S6_STEPS];       /* when each request was sent, 0 if never */
  int done;                    /* __atomic: the resume returned; the thread stops at its next wait */
} reqr;

/* 1 once t.gate() call k has come; 0 if the resume returned first. */
static int req_gate(reqr *q, int k)
{
  while (__atomic_load_n(&q->h->ngate, __ATOMIC_SEQ_CST) < k) {
    if (__atomic_load_n(&q->done, __ATOMIC_SEQ_CST)) return 0;
    thr_yield();
  }
  return 1;
}

static void req_main(void *p)
{
  reqr *q = (reqr *)p;
  int i;
  for (i = 0; i < q->n; i++) {
    double base = q->t0;
    if (q->s[i].gate > 0) {
      if (!req_gate(q, q->s[i].gate)) return;
      base = q->h->gate_t[q->s[i].gate];
    }
    if (!wait_until(base + q->s[i].ms, &q->done)) return;
    q->sent[i] = now_ms();
    cm_request(q->m, q->s[i].bits);
  }
  if (q->soft500 && req_gate(q, 1))
    while (wait_until(now_ms() + 0.5, &q->done)) cm_request(q->m, CM_RQ_SOFT);
}

/* One S6a run: a machine, one or more resumes, and the state after the last one. */
typedef struct s6res {
  outcome o;                   /* load_st, st (the last resume), free_st; the message after the last resume */
  int again, again_dead;       /* after ABORTED: the next cm_resume (-1: none), and its "machine is dead" */
  int aborting, soft_done;     /* cm_test_abort after the last resume */
  uint32_t req;
  long hooks, ghooks;          /* hook calls in all, and from the unit's first t.gate() (all if it has none) */
  double ms;                   /* from the unit's first HARD or CLOSE request to the return, -1 if none */
  double sent[S6_STEPS];       /* when each request of the unit was sent (0: never) */
  double t_ret;                /* when the unit's resume returned */
  int hook_active;             /* HOOK_ACTIVE was set after the last resume (13l) */
} s6res;

/* A new machine with the default spec and bios, under the watchdog (wd s). pre: cm_request bits before cm_load
** (13i). NULL only if cm_new fails.
*/
static cm_machine *s6_begin(const char *name, host *h, const char *bios, size_t len, uint32_t pre, double wd,
                            s6res *r)
{
  cm_machine *m;
  memset(r, 0, sizeof(*r));
  out_init(&r->o);
  r->again = -1;
  r->ms = -1;
  host_done(h);
  host_init(h);
  h->gate_hooks = -1;
  m = cm_new(LIMIT, KEY);
  if (m == NULL) return NULL;
  wd_arm(name, m, wd);
  h->m = m;
  if (pre != 0) cm_request(m, pre);
  r->o.load_st = cm_load(m, g_spec.data, g_spec.len, (const unsigned char *)bios, len);
  return m;
}

/* One work unit: cm_resume (no event) with the n requests of s, and SOFT every 500 us with soft500. */
static int s6_unit(cm_machine *m, host *h, const rstep *s, int n, int soft500, s6res *r)
{
  reqr q;
  thr_box b;
  thr_t t;
  int st, started = 0, i, ab, sd;
  uint32_t rq;
  double first = 0;
  memset(&q, 0, sizeof(q));
  q.m = m; q.h = h; q.s = s; q.n = n; q.soft500 = soft500;
  h->ngate = 0;
  h->gate_hooks = -1;
  h->hard_t = 0;
  b.fn = req_main; b.arg = &q;
  q.t0 = now_ms();
  if (n > 0 || soft500) started = thr_start(&t, &b);
  st = cm_resume(m, host_call, h, NULL, 0);
  r->t_ret = now_ms();
  __atomic_store_n(&q.done, 1, __ATOMIC_SEQ_CST);
  if (started) thr_join(t);
  cm_test_abort(m, &ab, &sd, &rq, &r->hooks);
  r->ghooks = h->gate_hooks >= 0 ? r->hooks - h->gate_hooks : r->hooks;
  for (i = 0; i < S6_STEPS; i++) {
    r->sent[i] = i < n ? q.sent[i] : 0;
    if (r->sent[i] > 0 && (s[i].bits & (RH | RC)) != 0 && (first == 0 || r->sent[i] < first)) first = r->sent[i];
  }
  if (h->hard_t > 0 && (first == 0 || h->hard_t < first)) first = h->hard_t;
  r->ms = first > 0 ? r->t_ret - first : -1;
  r->o.st = st;
  return st;
}

/* HOOK_ACTIVE (lj_obj.h) in the machine's global state, between calls: lua_gethookmask cannot show it (13l, F64). */
static int hook_flag_set(cm_machine *m)
{
  lua_State *L = (lua_State *)cm_test_state(m);
  return (G(L)->hookmask & HOOK_ACTIVE) != 0;
}

/* After the last unit: the message, cm_test_abort, HOOK_ACTIVE; after ABORTED one more cm_resume; cm_free. */
static void s6_end(cm_machine *m, host *h, s6res *r)
{
  long hk;
  if (m == NULL) return;
  out_msg(&r->o, m);
  cm_test_abort(m, &r->aborting, &r->soft_done, &r->req, &hk);
  r->hook_active = hook_flag_set(m);
  if (r->o.st == CM_ST_ABORTED) {
    r->again = cm_resume(m, host_call, h, NULL, 0);
    r->again_dead = r->again == CM_ST_INTERNAL && msg_eqz(m, "machine is dead");
  }
  wd_disarm();   /* before cm_free: the watchdog reads m */
  r->o.free_st = cm_free(m);
  h->m = NULL;
}

/* A machine with bios, one unit, the end. i21: cm_test_i21break's mode for the unit. */
static void s6_run(const char *name, host *h, const char *bios, size_t len, const rstep *s, int n, int i21,
                   int soft500, double wd, s6res *r)
{
  cm_machine *m = s6_begin(name, h, bios, len, 0, wd, r);
  if (m != NULL && r->o.load_st == CM_ST_OK) {
    cm_test_i21break(m, i21);
    s6_unit(m, h, s, n, soft500, r);
  }
  s6_end(m, h, r);
}

/* What every S6a case checks (S6a.md section 6.1): load and cm_free OK, HOOK_ACTIVE clear between calls (13l), and
** cm_test_abort's aborting: 1 after a hard abort that Lua code saw, 0 after one at cm_resume's entry (entry set) and
** after any other result. An abort's message is exactly CM_ABORT_TEXT with no traceback, and the next cm_resume
** gives INTERNAL "machine is dead".
*/
static int s6_ok(const s6res *r, int entry)
{
  if (r->o.load_st != CM_ST_OK || r->o.free_st != CM_ST_OK || r->hook_active) return 0;
  if (r->o.st != CM_ST_ABORTED) return r->aborting == 0;
  return r->aborting == !entry && msg_is(&r->o, CM_ABORT_TEXT) && r->o.tb == SIZE_MAX && r->again_dead;
}

/* The ERROR message starts with exactly head, then "\nstack traceback:". */
static int s6_head(const outcome *o, const char *head)
{
  static const char tb[] = "\nstack traceback:";
  return head_is(o, head) && o->tb != SIZE_MAX && o->len - o->tb >= sizeof(tb) - 1 &&
         memcmp(o->msg + o->tb, tb, sizeof(tb) - 1) == 0;
}

static const char *s6_show(const s6res *r, const host *h, char *b, size_t cap)
{
  char m[700];
  snprintf(b, cap, "%s (load %d, free %d, then %s); hook calls %ld, request to return %.3f ms; marks %d (%d while "
           "aborting), t.req %ld, reports \"%s\"; aborting %d, soft_done %d, request word 0x%x%s; message \"%s\"",
           st_name(r->o.st), r->o.load_st, r->o.free_st, st_name(r->again), r->ghooks, r->ms,
           __atomic_load_n(&h->marks, __ATOMIC_SEQ_CST), h->marks_ab, h->reqs, h->replog, r->aborting, r->soft_done,
           (unsigned)r->req, r->hook_active ? ", HOOK_ACTIVE set" : "", esc(r->o.msg, r->o.len, m, sizeof(m)));
  return b;
}

/* The filter text after a YIELD (a STRING record) into out, NUL-terminated and cut to fit; "" if there is none. */
static const char *filter_text(const cm_machine *m, char *out, size_t cap)
{
  size_t len, tb, n;
  const unsigned char *p = cm_message(m, &len, &tb);
  out[0] = '\0';
  if (tb != SIZE_MAX || len < 5 || p[0] != 4) return out;
  n = len - 5 < cap - 1 ? len - 5 : cap - 1;
  memcpy(out, p + 5, n);
  out[n] = '\0';
  return out;
}

/* One case of the table: a machine, one unit with the requests, the checks. */
typedef struct s6case {
  const char *name;
  const char *bios;            /* the bios; with file set, the name of a file under bios/ (bios_file) */
  int file;
  rstep s[S6_STEPS];           /* the requests; the first step with bits 0 ends them */
  int st;                      /* the expected status */
  const char *head;            /* ERROR: the first line, exactly; then "stack traceback:" */
  const char *tb1, *tb2;       /* ERROR: frame lines of the traceback (NULL: not checked) */
  int hmax, heq;               /* hook calls from the first t.gate(): at most hmax, exactly heq (0: not checked) */
  const char *rep;             /* the t.report lines joined by " / ", exactly; "" none (NULL: not checked) */
  int anymarks;                /* t.mark may run before the abort; otherwise it is never called */
  int reqs;                    /* t.req calls, exactly (0: not checked) */
  int nocall;                  /* no host call after the first t.gate() */
  int i21;                     /* cm_test_i21break's mode */
  int soft500;                 /* SOFT every 500 us from the first gate */
  double wd;                   /* the case watchdog in s (0: 10 s) */
} s6case;

/* Runs case c with the bios text (len bytes). An ABORTED case also checks that the first HARD or CLOSE request came
** under 100 ms before the return, and every case that t.mark never ran while aborting was 1.
*/
static void s6_check(const s6case *c, host *h, const char *bios, size_t len)
{
  s6res r;
  char b[1600];
  int n = 0, pass;
  while (n < S6_STEPS && c->s[n].bits != 0) n++;
  s6_run(c->name, h, bios, len, c->s, n, c->i21, c->soft500, c->wd > 0 ? c->wd : 10, &r);
  pass = s6_ok(&r, 0) && r.o.st == c->st && h->marks_ab == 0;
  if (c->st == CM_ST_ERROR) pass = pass && s6_head(&r.o, c->head) && (c->tb1 == NULL || tb_has(&r.o, c->tb1)) &&
                                   (c->tb2 == NULL || tb_has(&r.o, c->tb2));
  if (c->st == CM_ST_ABORTED) pass = pass && r.ms >= 0 && r.ms < 100;
  if (c->hmax > 0) pass = pass && r.ghooks <= c->hmax;
  if (c->heq > 0) pass = pass && r.ghooks == c->heq;
  if (c->rep != NULL) pass = pass && strcmp(h->replog, c->rep) == 0;
  if (!c->anymarks) pass = pass && h->marks == 0;
  if (c->reqs > 0) pass = pass && h->reqs == c->reqs;
  if (c->nocall) pass = pass && h->calls == h->gate_calls;
  check(pass, c->name, "%s", s6_show(&r, h, b, sizeof(b)));
  out_free(&r.o);
}

/* The bios texts of S6a.md section 6.1 and of the prototypes they come from (S6a.md 4.2, F37, F55). */
#define B_FIND "local s = string.rep('a', 1e4)\n"
#define B_EPCALL "error(tostring(ok) .. '|' .. e, 0)"
#define B_WRAPLOOP "local w = coroutine.wrap(function()\n  while true do t.mark(t.req(2)) end\nend)\n"
static const char B_LOOP[] = "while true do end";
static const char B_PCALL_LOOP[] = "while true do pcall(function() while true do end end) end";
static const char B_ONCE[] =
  "local n = 0\nfor i = 1, 2 do\n  local ok = pcall(function() local x = 0 while x < 4e8 do x = x + 1 end end)\n"
  "  if not ok then n = n + 1 end\nend\nerror('raised ' .. n, 0)";
static const char B_HM_SORT_DENSE[] =
  "local t2 = {} for i = 1, 2e5 do t2[i] = (i * 7919) % 2e5 end\nlocal m = t.mark\n"
  "local w = coroutine.wrap(function() while true do m() m() m() m() m() m() m() m() end end)\n"
  "while true do pcall(table.sort, t2, w) end";
static const char B_SPIN_OOM[] =
  "local function spin(n)\n  local i = 0 while i < n do i = i + 1 end\nend\nspin(1e5)\nt.capnow()\n"
  "local ok, e = pcall(spin, math.huge)\nt.report(e == 'not enough memory' and 1 or 2)\npcall(spin, math.huge)\n"
  "t.report(3)\nspin(math.huge)";
static const char B_LABELS_MULTI[] =
  "local p = {}\nfor i = 1, 65000 do p[i] = \"::l\" .. i .. \":: do end\" end\n"
  "local body = \"local function f() \" .. table.concat(p, \" \") .. \" end\\n\"\np = nil\n"
  "local s = string.rep(body, 8)\nbody = nil\nt.gate()\nlocal f, e = load(s)\nt.mark()\nwhile true do end";
static const char B_LOAD_WS[] = "t.gate()\nlocal f, e = load(t.ws)\nt.report(1)\nwhile true do end";
#define B_CASCADE(resume)                                                                                       \
  "local PER, LEVELS = 16000, 120\nlocal n, k = PER, LEVELS\nlocal chain, level\nchain = function()\n"         \
  "  if n == 0 then\n    if k == 0 then t.gate() while true do end end\n    k = k - 1; n = PER\n"                \
  "    " resume "\n    return\n  end\n  n = n - 1\n  pcall(chain)\nend\n"                                       \
  "level = function() table.sort({1, 2}, function() chain() return false end) end\nlevel()\nt.mark()\n"         \
  "while true do end"
static const char B_CASCADE_S[] = B_CASCADE("coroutine.resume(coroutine.create(level))");
static const char B_CASCADE_W[] = B_CASCADE("coroutine.wrap(level)()");
#define B_XPCALL_NEST(bottom)                                                                                   \
  "local runs = 0\nlocal function h(m) runs = runs + 1 for i = 1, 1e5 do end return m end\n"                    \
  "local function chain(n)\n  if n == 0 then t.gate() " bottom " end\n"                                         \
  "  local ok = xpcall(function() chain(n - 1) end, h)\n  return ok\nend\n"                                     \
  "table.sort({1, 2}, function() chain(4000) return false end)\nt.mark()\nerror(\"end runs=\" .. runs, 0)"
static const char B_FMT_CHAIN[] =
  "local N, D = 7990, 3\nlocal fmt = string.rep('%s', N)\nlocal function mk(level)\n  if level == D then\n"
  "    return coroutine.wrap(function() t.gate() while true do end end)\n  end\n  local inner = mk(level + 1)\n"
  "  local o = setmetatable({}, {__tostring = inner})\n  local args = {} for i = 1, N do args[i] = o end\n"
  "  return coroutine.wrap(function()\n    while true do local s = string.format(fmt, unpack(args)) end\n  end)\n"
  "end\nlocal w1 = mk(1)\nlocal o = setmetatable({}, {__tostring = w1})\n"
  "local args = {} for i = 1, N do args[i] = o end\nwhile true do pcall(string.format, fmt, unpack(args)) end";
static const char B_SORT_RESUME_FMT[] =
  "local N = 7990\nlocal inner = coroutine.wrap(function() t.gate() while true do end end)\n"
  "local o = setmetatable({}, {__tostring = inner})\nlocal args = {} for i = 1, N do args[i] = o end\n"
  "local fmt = string.rep('%s', N)\nlocal cos = {} for i = 1, 64 do cos[i] = coroutine.create(function() "
  "while true do local s = string.format(fmt, unpack(args)) end end) end\n"
  "while true do pcall(table.sort, cos, coroutine.resume) end";
#define B_FMT_PCALL_MT                                                                                          \
  "local mt = {}\nmt.__tostring = pcall\nmt.__call = function() t.gate() while true do end end\n"               \
  "local o = setmetatable({}, mt)\n"
static const char B_FORMAT_PCALL[] =
  B_FMT_PCALL_MT "local args = {} for i = 1, 7990 do args[i] = o end\nlocal fmt = string.rep('%s', 7990)\n"
  "while true do pcall(string.format, fmt, unpack(args)) end";
static const char B_FORMAT_PCALL_29K[] =
  B_FMT_PCALL_MT "local N = 29000\nlocal fmt = string.rep('%s', N)\n"
  "local function f(n, ...) if n == 0 then return string.format(fmt, ...) end return f(n - 1, o, ...) end\n"
  "while true do pcall(f, N) end";
#define B_FFLOOP(mt, fn)                                                                                        \
  "t.gate()\nlocal o = setmetatable({}, {" mt "})\nlocal ok, e = pcall(" fn ", o)\n"                            \
  "error(tostring(ok) .. \"|\" .. tostring(e), 0)"
static const char B_FF_TOSTRING[] = B_FFLOOP("__tostring = tostring", "tostring");
static const char B_FF_PAIRS[] = B_FFLOOP("__pairs = pairs", "pairs");
static const char B_FF_IPAIRS[] = B_FFLOOP("__ipairs = ipairs", "ipairs");
static const char B_FF_CALL[] =
  "-- __call = tostring and __tostring = the object itself: tostring(o) tail-calls o, which calls tostring(o, "
  "o) ...\nt.gate()\nlocal mt = {}\nlocal o = setmetatable({}, mt)\nmt.__call = tostring\nmt.__tostring = o\n"
  "local ok, e = pcall(tostring, o)\nerror(tostring(ok) .. \"|\" .. tostring(e), 0)";
#define B_FMT_MAXN(n)                                                                                           \
  "local o = setmetatable({}, {__tostring = table.maxn})\nfor i = 1, 4194304 do o[i] = true end\n"              \
  "for i = 2, 4194304 do o[i] = nil end\nlocal N = " n "\nlocal args = {}\nfor i = 1, N do args[i] = o end\n"   \
  "local f = string.rep('%s', N)\nt.gate()\nlocal s = string.format(f, unpack(args))\nt.report(#s)\n"           \
  "while true do end"
static const char B_FMT_MAXN_7990[] = B_FMT_MAXN("7990");
#define B_MAXDBL_ARGS(n) "local args = {}\nfor i = 1, " n " do args[i] = 1.7976931348623157e308 end\n"
#define B_NORMAL_TAIL(var) "t.report((not ok and " var " == want) and 1 or 2)\nerror(\"done\", 0)"
static const char B_FMT_SOFT_NORMAL[] =
  "local N = 7990\n" B_MAXDBL_ARGS("N") "local f = string.rep('%s,', N)\nlocal want = string.format(f, unpack(args))\n"
  "t.gate()\nlocal ok, e = pcall(string.format, f, unpack(args))\nlocal s = string.format(f, unpack(args))\n"
  B_NORMAL_TAIL("s");
#define B_MAX_LONG(fn)                                                                                          \
  "local s = string.rep('1', 1000000)\nlocal gated = false\nlocal function f(n, ...)\n  if n == 0 then\n"      \
  "    if not gated then gated = true t.gate() end\n    return " fn "(...)\n  end\n  return f(n - 1, s, ...)\n" \
  "end\nwhile true do pcall(f, 29000) end"
static const char B_MAX_LONG_MAX[] = B_MAX_LONG("math.max");
static const char B_CHAR_LONG[] =
  "local s = '1' .. string.rep('0', 1000000) .. 'e-1000000'\nlocal args = {}\nfor i = 1, 7990 do args[i] = s end\n"
  "t.gate()\nwhile true do pcall(string.char, unpack(args)) end";
static const char B_CONCAT_MAXDBL[] =
  "local x = {} for i = 1, 2000000 do x[i] = 1.7976931348623157e308 end\nt.gate()\nlocal s = table.concat(x)\n"
  "error('done ' .. #s, 0)";
#define B_INSERT_SPARSE(m)                                                                                      \
  "local A, H, M = 4096, 2100, " m "\nlocal parts = {}\nfor i = 1, H do parts[i] = 'k' .. i .. '=true,' end\n"  \
  "local tab = load('return {' .. string.rep('true,', A) .. table.concat(parts) .. '}')()\n"                    \
  "for i = 1, H do tab['k' .. i] = nil end\nlocal b = A + 1\nfor j = 0, M do tab[b * 2^j] = true end\n"
static const char B_INSERT[] =
  B_INSERT_SPARSE("17") "t.report(#tab)\nt.gate()\ntable.insert(tab, 1, true)\nwhile true do end";
#define B_AFTER_PCALL "t.report(1)\nerror('after pcall: ' .. tostring(ok) .. '|' .. tostring(e):sub(1, 60), 0)"
#define B_SOFT_ARGS(s) s "\nlocal args = {}\nfor i = 1, 7990 do args[i] = s end\nt.gate()\n"
static const char B_SOFT_CHAR[] =
  B_SOFT_ARGS("local s = string.rep('0', 100000) .. '65'") "local ok, e = pcall(string.char, unpack(args))\n"
  B_AFTER_PCALL;

static const s6case S6_CASES[] = {
  /* 13b: the soft-abort texts. SOFT 100 ms after the resume began, or after the gate where the bios has one. */
  {.name = "13b soft text: a loop", .bios = B_LOOP, .s = {{RS, 100, 0}}, .st = CM_ST_ERROR,
   .head = "bios.lua:1: " CM_ABORT_TEXT},
  {.name = "13b soft text: a loop in f", .bios = "local function f()\n  while true do end\nend\nf()\n",
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "bios.lua:2: " CM_ABORT_TEXT,
   .tb1 = "\n\tbios.lua: in local 'f'", .tb2 = "\n\tbios.lua:4: in main chunk"},
  {.name = "13b soft text: pcall", .bios = "local ok, e = pcall(function()\n  while true do end\nend)\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: pcall(string.find)",
   .bios = B_FIND "local ok, e = pcall(string.find, s, '.-.-.-.-b$')\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: pcall(string.match)",
   .bios = B_FIND "local ok, e = pcall(string.match, s, '.-.-.-.-b$')\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: pcall(string.gsub)",
   .bios = B_FIND "local ok, e = pcall(string.gsub, s, '.-.-.-.-b$', 'x')\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: string.find in a wrapping function",
   .bios = B_FIND "local ok, e = pcall(function() return string.find(s, '.-.-.-.-b$') end)\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: a gmatch loop",
   .bios = B_FIND "t.gate()\nlocal ok, e = pcall(function()\n  for x in s:gmatch('.-.-.-.-b$') do end\nend)\n" B_EPCALL,
   .s = {{RS, 100, 1}}, .st = CM_ST_ERROR, .head = "false|bios.lua:4: " CM_ABORT_TEXT},
  {.name = "13b soft text: an uncaught string.find", .bios = B_FIND "t.gate()\nstring.find(s, '.-.-.-.-b$')\n",
   .s = {{RS, 100, 1}}, .st = CM_ST_ERROR, .head = "bios.lua:3: " CM_ABORT_TEXT},
  {.name = "13b soft text: a sort comparator",
   .bios = "local ok, e = pcall(table.sort, {3, 2, 1}, function(a, b)\n  while true do end\nend)\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: table.remove (a builtin)",
   .bios = "local t = {} for i = 1, 3e5 do t[i] = i end\nlocal ok, e = pcall(function()\n"
           "  while true do table.remove(t, 1) t[#t + 1] = 0 end\nend)\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:3: " CM_ABORT_TEXT},
  {.name = "13b soft text: a coroutine",
   .bios = "local co = coroutine.create(function()\n  while true do end\nend)\nlocal ok, e = coroutine.resume(co)\n"
           "error(tostring(ok) .. '|' .. e .. '|' .. coroutine.status(co), 0)",
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT "|dead"},
  {.name = "13b soft text: a wrap function",
   .bios = "local ok, e = pcall(coroutine.wrap(function()\n  while true do end\nend))\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: xpcall with a handler (planned deviation, no H:)",
   .bios = "local ok, e = xpcall(function()\n  while true do end\nend, function(m) return 'H:' .. m end)\n" B_EPCALL,
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  {.name = "13b soft text: a looping xpcall handler (planned deviation)",
   .bios = "local ok, e = xpcall(function() error('boom') end, function(m)\n  while true do end\nend)\n"
           "error(tostring(ok) .. '|' .. tostring(e), 0)",
   .s = {{RS, 100, 0}}, .st = CM_ST_ERROR, .head = "false|bios.lua:2: " CM_ABORT_TEXT},
  /* 13c: once per work unit (the cases with more than one resume are in test_s6_units). */
  {.name = "13c two bounded loops, SOFT sent twice in the unit: one raised", .bios = B_ONCE,
   .s = {{RS, 50, 0}, {RS, 150, 0}}, .st = CM_ST_ERROR, .head = "raised 1"},
  {.name = "13c SOFT from a host call (t.req(1) on line 1)", .bios = "t.req(1)\nlocal x = 1\nerror('not raised', 0)",
   .st = CM_ST_ERROR, .head = "bios.lua:2: " CM_ABORT_TEXT},
  /* 13d and 13e: hard-abort shapes, HARD 100 ms (150 ms for a compiled parent) after the resume began. */
  {.name = "13d/13e hard: a loop (a hook yield)", .bios = B_LOOP, .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a pcall loop", .bios = B_PCALL_LOOP, .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a looping xpcall body and handler",
   .bios = "while true do xpcall(function() while true do end end, function() while true do end end) end",
   .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a handler looping after error",
   .bios = "while true do xpcall(function() error('x') end, function() while true do end end) end",
   .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: three nested coroutines",
   .bios = "local function mk(f) return coroutine.create(f) end\nlocal c3 = mk(function() while true do end end)\n"
           "local c2 = mk(function() while true do coroutine.resume(c3) end end)\n"
           "local c1 = mk(function() while true do coroutine.resume(c2) end end)\n"
           "while true do coroutine.resume(c1) end",
   .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: pcall(coroutine.wrap(loop))",
   .bios = "while true do pcall(coroutine.wrap(function() while true do end end)) end", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  {.name = "13d hard: a gsub callback loop",
   .bios = "while true do pcall(string.gsub, 'a', 'a', function() while true do end end) end", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  {.name = "13d hard: a sort comparator loop",
   .bios = "while true do pcall(table.sort, {3, 2, 1, 5, 4}, function(a, b) while true do end end) end",
   .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: string.find in a pcall loop",
   .bios = B_FIND "while true do pcall(string.find, s, '.-.-.-.-b$') end",
   .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a compiled parent resumes a wrap function",
   .bios = "local w = coroutine.wrap(function() for i = 1, 2e5 do coroutine.yield() end while true do end end)\n"
           "while true do w() end", .s = {{RH, 150, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a compiled parent resumes a coroutine",
   .bios = "local co = coroutine.create(function() for i = 1, 2e5 do coroutine.yield() end while true do end end)\n"
           "while true do coroutine.resume(co) end", .s = {{RH, 150, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: gsub with a wrap function",
   .bios = "local w = coroutine.wrap(function() while true do end end)\n"
           "while true do pcall(string.gsub, string.rep('a', 3e6), 'a', w) end", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  {.name = "13d hard: sort with a wrap comparator",
   .bios = "local t = {} for i = 1, 2e5 do t[i] = (i * 7919) % 2e5 end\n"
           "while true do pcall(table.sort, t, coroutine.wrap(function() while true do end end)) end",
   .s = {{RH, 150, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d hard: a gsub table replacement whose __index calls a wrap function",
   .bios = "local w = coroutine.wrap(function() while true do end end)\n"
           "local r = setmetatable({}, {__index = function(t, k) return w() end})\n"
           "while true do pcall(string.gsub, string.rep('a', 3e6), 'a', r) end", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  {.name = "13d hard: load(coroutine.wrap(loop))",
   .bios = "while true do load(coroutine.wrap(function() while true do end end)) end", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  {.name = "13d hard: string.format with a looping __tostring (not yieldable, F38)",
   .bios = "local o = setmetatable({}, {__tostring = function() while true do end end})\n"
           "while true do pcall(string.format, \"%s\", o) end", .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13d no host call after the abort: r_hm_sort_dense", .bios = B_HM_SORT_DENSE, .s = {{RH, 150, 0}},
   .st = CM_ST_ABORTED, .anymarks = 1},
  {.name = "13d no host call after the abort: e_sort_wrap_host",
   .bios = B_WRAPLOOP "local x = {} for i = 1, 100 do x[i] = i end\nlocal ok, e = pcall(table.sort, x, w)\n"
           "t.report(ok and 1 or 2)\nwhile true do end", .st = CM_ST_ABORTED, .rep = ""},
  {.name = "13d no host call after the abort: e_sort_lt_is_wrap",
   .bios = B_WRAPLOOP "local mt = {__lt = w}\nlocal x = {} for i = 1, 100 do x[i] = setmetatable({}, mt) end\n"
           "local ok, e = pcall(table.sort, x)\nt.report(ok and 1 or 2)\nwhile true do end", .st = CM_ST_ABORTED,
   .rep = ""},
  {.name = "13d no host call after the abort: sort_host_cmp (I18)",
   .bios = "t.gate()\nlocal x = {2, 2, 2, 2, 2}\nlocal ok, e = pcall(table.sort, x, t.req)\nt.mark()\n"
           "while true do end",
   .st = CM_ST_ABORTED, .reqs = 1},
  {.name = "13e aborting maps LUAJIT_ERRABORT: an uncaught throw in a gsub callback",
   .bios = "string.gsub('a', 'a', function() while true do end end)", .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13e aborting maps lua_resume 0: return pcall(string.gsub, ...)",
   .bios = "return pcall(string.gsub, 'a', 'a', function() while true do end end)", .s = {{RH, 100, 0}},
   .st = CM_ST_ABORTED},
  /* 13g, 13j, 13k */
  {.name = "13g t.req(2) from phase 2", .bios = "t.req(2)\nt.mark()\nerror('not stopped', 0)", .st = CM_ST_ABORTED},
  {.name = "13g t.closeme() from phase 2", .bios = "t.closeme()\nt.mark()\nerror('not stopped', 0)",
   .st = CM_ST_ABORTED},
  {.name = "13j out of memory: SOFT gives \"not enough memory\" and is used up, then HARD", .bios = B_SPIN_OOM,
   .s = {{RS, 100, 0}, {RH, 400, 0}}, .st = CM_ST_ABORTED, .rep = "1"},
  {.name = "13k HARD in a load reader loop (D39, D49)",
   .bios = "while true do load(function() while true do end end) end", .s = {{RH, 100, 0}}, .st = CM_ST_ABORTED},
  {.name = "13k SOFT inside a reader, then HARD in a later loop (D39)",
   .bios = "t.gate()\nlocal f, e = load(function()\n  while true do end\nend)\n"
           "t.report(tostring(f) .. '|' .. tostring(e))\nwhile true do end",
   .s = {{RS, 100, 1}, {RH, 400, 1}}, .st = CM_ST_ABORTED, .rep = "nil|bios.lua:3: " CM_ABORT_TEXT},
  /* 13n: the parser (D48) */
  {.name = "13n labels_multi HARD", .bios = B_LABELS_MULTI, .s = {{RH, 50, 1}}, .st = CM_ST_ABORTED},
  {.name = "13n labels_multi CLOSE", .bios = B_LABELS_MULTI, .s = {{RC, 50, 1}}, .st = CM_ST_ABORTED},
  {.name = "13n random_hard", .bios = "t.gate()\nlocal f, e = load(math.random)\nt.mark()\nwhile true do end",
   .s = {{RH, 50, 1}}, .st = CM_ST_ABORTED},
  {.name = "13n skip_soft_soft_hard (no skip, F72)",
   .bios = "local src = \"local a local x = a\" .. string.rep(\" or a\", 1e5)\nt.gate()\n"
           "local ok1, e1 = pcall(load, src)\nt.report(ok1 and 1 or 2)\nlocal ok2, e2 = pcall(load, src)\nt.mark()\n"
           "while true do end",
   .s = {{RS, 20, 1}, {RS, 1500, 1}, {RH, 2600, 1}}, .st = CM_ST_ABORTED, .rep = "2"},
  {.name = "13n soft_load_string (scenario 68)",
   .bios = "local src = string.rep(\"x = 1 \", 2e6)\nt.gate()\nlocal ok, f = pcall(load, src)\n"
           "error(tostring(ok) .. \"|\" .. tostring(f), 0)",
   .s = {{RS, 20, 1}}, .st = CM_ST_ERROR, .head = "false|bios.lua:3: " CM_ABORT_TEXT,
   .tb1 = "\n\t[C]: in function 'error'", .tb2 = "\n\tbios.lua:4: in main chunk"},
  {.name = "13n soft_load_reader_one (scenario 68b, planned deviation)",
   .bios = "local src = string.rep(\"x = 1 \", 2e6)\nlocal done = false\nlocal function rd()\n"
           "  if done then return nil end\n  done = true\n  return src\nend\nt.gate()\nlocal f, e = load(rd)\n"
           "error(tostring(f) .. \"|\" .. tostring(e), 0)",
   .s = {{RS, 20, 1}}, .st = CM_ST_ERROR, .head = "nil|bios.lua:9: " CM_ABORT_TEXT},
  {.name = "13n winnest: a stack overflow inside the parser is raised from load",
   .bios = "local K = 8\nlocal src = string.rep(\"local function f() \", 60) .. string.rep(\"end \", 60)\n"
           "local max, target, res = 0, math.huge, \"not reached\"\nlocal function f(n)\n  max = n\n"
           "  if n >= target then\n    local ok, e, e2 = pcall(load, src)\n"
           "    res = tostring(ok) .. \"|\" .. tostring(e) .. \"|\" .. tostring(e2)\n    error(\"LEAF \" .. res, 0)\n"
           "  end\n  f(n + 1)\nend\npcall(f, 1)\ntarget = max - K\nlocal ok, e = pcall(f, 1)\nerror(tostring(e), 0)",
   .st = CM_ST_ERROR, .head = "LEAF false|stack overflow|nil"},
  /* 13p: a host-function load reader (F56, I18) */
  {.name = "13p load(t.ws) HARD", .bios = B_LOAD_WS, .s = {{RH, 50, 1}}, .st = CM_ST_ABORTED, .rep = ""},
  {.name = "13p load(t.ws) CLOSE", .bios = B_LOAD_WS, .s = {{RC, 50, 1}}, .st = CM_ST_ABORTED, .rep = ""},
  /* 13q: the abort error, the bios-only yield and the format poll; requests 100 ms after the gate */
  {.name = "13q cascadeS_120 HARD", .bios = B_CASCADE_S, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED},
  {.name = "13q cascadeS_120 CLOSE", .bios = B_CASCADE_S, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED},
  {.name = "13q cascadeW_120 HARD", .bios = B_CASCADE_W, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 130},
  {.name = "13q xpcall_nest HARD", .bios = B_XPCALL_NEST("while true do end"), .s = {{RH, 100, 1}},
   .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q xpcall_guard HARD", .bios = B_XPCALL_NEST("while true do t.nop() end"), .s = {{RH, 100, 1}},
   .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q load_string_nest HARD",
   .bios = "local src = string.rep(\"x = 1 \", 1e6)\nlocal function chain(n)\n"
           "  if n == 0 then t.gate() while true do load(src) end end\n  pcall(chain, n - 1)\nend\n"
           "table.sort({1, 2}, function() chain(8000) return false end)\nt.mark()\nwhile true do end",
   .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q load_reader_nest HARD",
   .bios = "local piece = string.rep(\"x = 1 \", 1e4)\nlocal function chain(n)\n  if n == 0 then\n    t.gate()\n"
           "    while true do\n      local k = 0\n"
           "      load(function() k = k + 1 if k > 100 then return nil end return piece end)\n    end\n  end\n"
           "  pcall(chain, n - 1)\nend\ntable.sort({1, 2}, function() chain(8000) return false end)\nt.mark()\n"
           "while true do end",
   .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q fmt_chain HARD", .bios = B_FMT_CHAIN, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10,
   .nocall = 1},
  {.name = "13q fmt_chain CLOSE", .bios = B_FMT_CHAIN, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10,
   .nocall = 1},
  {.name = "13q sort_resume_fmt HARD", .bios = B_SORT_RESUME_FMT, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10},
  {.name = "13q sort_resume_fmt CLOSE", .bios = B_SORT_RESUME_FMT, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10},
  {.name = "13q format_pcall HARD", .bios = B_FORMAT_PCALL, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q format_pcall CLOSE", .bios = B_FORMAT_PCALL, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13q format_pcall_29k HARD", .bios = B_FORMAT_PCALL_29K, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 30},
  {.name = "13q format_pcall_29k CLOSE", .bios = B_FORMAT_PCALL_29K, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 30},
  /* 13r: C work with no bytecode (D50, I21); requests 100 ms after the gate unless given */
  {.name = "13r ffloop_tostring HARD", .bios = B_FF_TOSTRING, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_tostring CLOSE", .bios = B_FF_TOSTRING, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_tostring SOFT (planned deviation)", .bios = B_FF_TOSTRING, .s = {{RS, 100, 1}},
   .st = CM_ST_ERROR, .head = "false|bios.lua:3: " CM_ABORT_TEXT},
  {.name = "13r ffloop_pairs HARD", .bios = B_FF_PAIRS, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_pairs CLOSE", .bios = B_FF_PAIRS, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_pairs SOFT (planned deviation)", .bios = B_FF_PAIRS, .s = {{RS, 100, 1}},
   .st = CM_ST_ERROR, .head = "false|bios.lua:3: " CM_ABORT_TEXT},
  {.name = "13r ffloop_ipairs HARD", .bios = B_FF_IPAIRS, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_ipairs CLOSE", .bios = B_FF_IPAIRS, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_ipairs SOFT (planned deviation)", .bios = B_FF_IPAIRS, .s = {{RS, 100, 1}},
   .st = CM_ST_ERROR, .head = "false|bios.lua:3: " CM_ABORT_TEXT},
  {.name = "13r ffloop_call HARD", .bios = B_FF_CALL, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_call CLOSE", .bios = B_FF_CALL, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13r ffloop_call SOFT (planned deviation)", .bios = B_FF_CALL, .s = {{RS, 100, 1}},
   .st = CM_ST_ERROR, .head = "false|bios.lua:7: " CM_ABORT_TEXT},
  {.name = "13r fmt_maxn N=7990 HARD", .bios = B_FMT_MAXN_7990, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10, .rep = ""},
  {.name = "13r fmt_maxn N=7990 CLOSE", .bios = B_FMT_MAXN_7990, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10, .rep = ""},
  {.name = "13r fmt_maxn N=100 SOFT (planned deviation)", .bios = B_FMT_MAXN("100"), .s = {{RS, 50, 1}},
   .st = CM_ST_ERROR, .head = "bios.lua:9: " CM_ABORT_TEXT, .tb1 = "\n\t[C]: in field 'format'",
   .tb2 = "\n\tbios.lua:9: in main chunk"},
  {.name = "13r fmt_soft_normal (I21)", .bios = B_FMT_SOFT_NORMAL, .s = {{RS, 50, 1}, {RS, 100, 1}},
   .st = CM_ST_ERROR, .head = "done", .heq = 2, .rep = "1"},
  {.name = "13r fmt_soft_normal with cm_test_i21break mode 1: the push corrupts the output",
   .bios = B_FMT_SOFT_NORMAL, .s = {{RS, 50, 1}, {RS, 100, 1}}, .st = CM_ST_ERROR, .head = "done", .rep = "2",
   .i21 = 1},
  /* 13s: the sweep's polls (D50); requests 100 ms after the gate unless given */
  {.name = "13s max_long HARD", .bios = B_MAX_LONG_MAX, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 30},
  {.name = "13s max_long CLOSE", .bios = B_MAX_LONG_MAX, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 30},
  {.name = "13s min_long HARD", .bios = B_MAX_LONG("math.min"), .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 30},
  {.name = "13s char_long HARD", .bios = B_CHAR_LONG, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s char_long CLOSE", .bios = B_CHAR_LONG, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s concat_maxdbl HARD", .bios = B_CONCAT_MAXDBL, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s concat_maxdbl CLOSE", .bios = B_CONCAT_MAXDBL, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10},
  {.name = "13s concat_jit HARD", .bios = "jit_concat_100.lua", .file = 1, .s = {{RH, 100, 1}},
   .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s insert_sparse HARD", .bios = B_INSERT, .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10,
   .rep = "537001984"},
  {.name = "13s insert_sparse CLOSE", .bios = B_INSERT, .s = {{RC, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10,
   .rep = "537001984"},
  {.name = "13s unpack_coll CLOSE", .bios = "soft_unpack.lua", .file = 1, .s = {{RC, 50, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10, .wd = 60},
  {.name = "13s unpack_coll HARD", .bios = "soft_unpack.lua", .file = 1, .s = {{RH, 50, 1}}, .st = CM_ST_ABORTED,
   .hmax = 10, .wd = 60},
  {.name = "13s cat_unpack HARD 1 ms after the gate", .bios = "cat_unpack_coll_4096.lua", .file = 1,
   .s = {{RH, 1, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s cat_unpack CLOSE", .bios = "cat_unpack_coll_4096.lua", .file = 1, .s = {{RC, 100, 1}},
   .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s set_scan SOFT, then HARD", .bios = "class_u29_hard.lua", .file = 1,
   .s = {{RS, 50, 1}, {RH, 100, 2}}, .st = CM_ST_ABORTED, .heq = 2},
  {.name = "13s set_scan SOFT, then CLOSE", .bios = "class_u29_hard.lua", .file = 1,
   .s = {{RS, 50, 1}, {RC, 100, 2}}, .st = CM_ST_ABORTED, .heq = 2},
  {.name = "13s fmt_concat HARD",
   .bios = "local o = setmetatable({}, {__tostring = table.concat})\nfor i = 1, 2097152 do o[i] = 1e308 end\n"
           "t.gate()\nlocal ok, e = pcall(string.format, '%s%s', o, o)\n"
           "error(tostring(ok) .. '|' .. tostring(e and #e), 0)",
   .s = {{RH, 100, 1}}, .st = CM_ST_ABORTED, .hmax = 10},
  {.name = "13s soft_max (planned deviation)",
   .bios = B_SOFT_ARGS("local s = string.rep('1', 100000)") "local ok, e = pcall(math.max, unpack(args))\n"
           B_AFTER_PCALL,
   .s = {{RS, 50, 1}}, .st = CM_ST_ERROR, .head = "after pcall: false|bios.lua:5: " CM_ABORT_TEXT, .heq = 1,
   .rep = "1"},
  {.name = "13s soft_char (planned deviation)", .bios = B_SOFT_CHAR, .s = {{RS, 50, 1}}, .st = CM_ST_ERROR,
   .head = "after pcall: false|bios.lua:5: " CM_ABORT_TEXT, .heq = 1, .rep = "1"},
  {.name = "13s soft_concat (planned deviation)",
   .bios = B_MAXDBL_ARGS("40000") "local x = 0\nt.gate()\nlocal ok, e = pcall(table.concat, args, ',')\n"
           B_AFTER_PCALL,
   .s = {{RS, 50, 1}}, .st = CM_ST_ERROR, .head = "after pcall: false|bios.lua:5: " CM_ABORT_TEXT, .heq = 1,
   .rep = "1"},
  {.name = "13s soft_insert (planned deviation)",
   .bios = B_INSERT_SPARSE("12") "t.gate()\nlocal ok, e = pcall(table.insert, tab, 1, true)\n" B_AFTER_PCALL,
   .s = {{RS, 50, 1}}, .st = CM_ST_ERROR, .head = "after pcall: false|bios.lua:9: " CM_ABORT_TEXT, .heq = 1,
   .rep = "1"},
  {.name = "13s soft_unpack (planned deviation)", .bios = "soft_unpack.lua", .file = 1, .s = {{RS, 50, 1}},
   .st = CM_ST_ERROR, .head = "after pcall: false|bios.lua:51: " CM_ABORT_TEXT, .heq = 1, .rep = "1", .wd = 60},
  {.name = "13s soft_cat_top (planned deviation, the saved PC)", .bios = "soft_cat_top.lua", .file = 1,
   .s = {{RS, 50, 1}}, .st = CM_ST_ERROR, .head = "bios.lua:6: " CM_ABORT_TEXT, .heq = 1, .rep = ""},
  {.name = "13s soft_cat_fn (Cobalt's text)", .bios = "soft_cat_fn.lua", .file = 1, .s = {{RS, 50, 1}},
   .st = CM_ST_ERROR, .head = "after pcall: false|bios.lua:6: " CM_ABORT_TEXT, .heq = 1, .rep = "1"},
  {.name = "13s soft_cat CLOSE 50 ms after the gate", .bios = "soft_cat.lua", .file = 1, .s = {{RC, 50, 1}},
   .st = CM_ST_ABORTED, .heq = 2},
  {.name = "13s soft_char HARD 50 ms after the gate", .bios = B_SOFT_CHAR, .s = {{RH, 50, 1}}, .st = CM_ST_ABORTED,
   .heq = 2},
  {.name = "13s concat_soft_normal (I21)",
   .bios = "local N = 7990\n" B_MAXDBL_ARGS("N") "local want = table.concat(args, ',')\nt.gate()\n"
           "local ok, e = pcall(table.concat, args, ',')\nlocal s = table.concat(args, ',')\n" B_NORMAL_TAIL("s"),
   .s = {{RS, 50, 1}, {RS, 100, 1}}, .st = CM_ST_ERROR, .head = "done", .heq = 2, .rep = "1"},
  {.name = "13s concat_soft_normal with cm_test_i21break mode 1: corrupted, memory-safely",
   .bios = "local N = 7990\n" B_MAXDBL_ARGS("N") "local want = table.concat(args, ',')\nt.gate()\n"
           "local ok, e = pcall(table.concat, args, ',')\nlocal s = table.concat(args, ',')\n" B_NORMAL_TAIL("s"),
   .s = {{RS, 50, 1}, {RS, 100, 1}}, .st = CM_ST_ERROR, .head = "done", .rep = "2", .i21 = 1},
  {.name = "13s i21_break_char with cm_test_i21break mode 1 (I22)",
   .bios = "local s = string.rep('0', 100000) .. '65'\nlocal N = 7990\nlocal args = {}\n"
           "for i = 1, N do args[i] = s end\nlocal want = string.rep('A', N)\nt.gate()\n"
           "local ok, e = pcall(string.char, unpack(args))\nlocal r = string.char(unpack(args))\n" B_NORMAL_TAIL("r"),
   .s = {{RS, 50, 1}, {RS, 100, 1}}, .st = CM_ST_ERROR, .head = "done", .rep = "1", .i21 = 1},
  {.name = "13s i21_break_unpack with cm_test_i21break mode 2, SOFT every 500 us (I22, F75)",
   .bios = "i21_break_unpack.lua", .file = 1, .st = CM_ST_ERROR, .head = "done", .rep = "1", .i21 = 2,
   .soft500 = 1, .wd = 60}
};

static void test_s6_table(host *h)
{
  size_t i, len;
  for (i = 0; i < sizeof(S6_CASES) / sizeof(S6_CASES[0]); i++) {
    const s6case *c = &S6_CASES[i];
    char *text = NULL;
    if (c->file) {
      text = bios_file(c->bios, &len);
      if (text == NULL) {
        check(0, c->name, "cannot read the bios file %s under docs/port-1.21.1/artifacts/s6a/bios/", c->bios);
        continue;
      }
    }
    s6_check(c, h, text != NULL ? text : c->bios, text != NULL ? len : strlen(c->bios));
    free(text);
  }
}

/* 13a: the hook after cm_load only; cm_request(NULL). */
static void test_s6_hook(void)
{
  cm_machine *m = cm_new(LIMIT, KEY), *bad = cm_new(LIMIT, KEY);
  lua_State *L = (lua_State *)cm_test_state(m);
  int none = lua_gethook(L) == NULL, ld, ld2, hook, mask, count, none2, rq;
  ld = load_z(m, "coroutine.yield()");
  hook = lua_gethook(L) != NULL;
  mask = lua_gethookmask(L);
  count = lua_gethookcount(L);
  ld2 = load_z(bad, "x = = 1");
  none2 = lua_gethook((lua_State *)cm_test_state(bad)) == NULL;
  rq = cm_request(NULL, CM_RQ_HARD);
  check(none && ld == CM_ST_OK && hook && mask == LUA_MASKCOUNT && count == 10000 && ld2 == CM_ST_ERROR && none2 &&
        rq == CM_ST_INTERNAL && cm_free(m) == CM_ST_OK && cm_free(bad) == CM_ST_OK,
        "13a the count hook exists after cm_load only; cm_request(NULL) is INTERNAL",
        "before cm_load: %s; load %d: hook %s, mask %d, count %d; failed load %d: %s; cm_request(NULL) %d",
        none ? "none" : "set", ld, hook ? "set" : "none", mask, count, ld2, none2 ? "none" : "set", rq);
}

/* 13c (the units and the idle requests) and 13l (the hook stays). */
static void test_s6_units(host *h)
{
  static const rstep soft50[1] = {{RS, 50, 0}}, hard100[1] = {{RH, 100, 0}};
  static const char bios[] =
    "while true do\n  local ok, e = pcall(function() while true do end end)\n  coroutine.yield(e)\nend";
  s6res r;
  cm_machine *m;
  lua_State *L;
  char b[1600], f[3][80];
  int i, units = 0, act = 0, count = -1, mask = -1, st;
  m = s6_begin("13c three units", h, bios, sizeof(bios) - 1, 0, 10, &r);
  for (i = 0; i < 3 && r.o.load_st == CM_ST_OK; i++) {
    st = s6_unit(m, h, soft50, 1, 0, &r);
    filter_text(m, f[i], sizeof(f[i]));
    if (st != CM_ST_YIELD || strcmp(f[i], "bios.lua:2: " CM_ABORT_TEXT) != 0) break;
    units++;
    act += hook_flag_set(m);
    cm_request(m, 0);
  }
  if (m != NULL) {
    L = (lua_State *)cm_test_state(m);
    count = lua_gethookcount(L);
    mask = lua_gethookmask(L);
  }
  if (units == 3) s6_unit(m, h, hard100, 1, 0, &r);
  s6_end(m, h, &r);
  check(units == 3 && act == 0 && s6_ok(&r, 0) && r.o.st == CM_ST_ABORTED && r.ms >= 0 && r.ms < 100,
        "13c three units of pcall(loop); coroutine.yield(e), cm_request(0) after each: three YIELDs, then HARD",
        "%d units with the filter \"bios.lua:2: %s\", HOOK_ACTIVE after %d; then %s", units, CM_ABORT_TEXT, act,
        s6_show(&r, h, b, sizeof(b)));
  check(count == 10000 && mask == LUA_MASKCOUNT, "13l the hook stays: count and mask after the three units",
        "count %d, mask %d", count, mask);
  out_free(&r.o);

  /* SOFT while idle, then cm_request(0): the next unit runs normally. */
  {
    static const char clear[] = "local x = 0 while x < 3e7 do x = x + 1 end coroutine.yield('done') error('end', 0)";
    m = s6_begin("13c SOFT while idle, cleared", h, clear, sizeof(clear) - 1, 0, 10, &r);
    cm_request(m, RS);
    cm_request(m, 0);
    st = r.o.load_st == CM_ST_OK ? s6_unit(m, h, NULL, 0, 0, &r) : -1;
    filter_text(m, f[0], sizeof(f[0]));
    s6_end(m, h, &r);
    check(st == CM_ST_YIELD && strcmp(f[0], "done") == 0 && s6_ok(&r, 0) && r.soft_done == 0,
          "13c SOFT requested while idle, then cm_request(0): the next unit runs normally", "filter \"%s\"; %s", f[0],
          s6_show(&r, h, b, sizeof(b)));
    out_free(&r.o);
  }
  /* SOFT while idle, not cleared: the next resume raises before line 2's host call (F41). */
  {
    static const char idle[] = "coroutine.yield('a')\nt.mark()\nlocal x = 0 while x < 3e7 do x = x + 1 end";
    int st1 = -1;
    m = s6_begin("13c SOFT while idle, not cleared", h, idle, sizeof(idle) - 1, 0, 10, &r);
    if (r.o.load_st == CM_ST_OK) st1 = s6_unit(m, h, NULL, 0, 0, &r);
    cm_request(m, RS);
    if (st1 == CM_ST_YIELD) s6_unit(m, h, NULL, 0, 0, &r);
    s6_end(m, h, &r);
    check(st1 == CM_ST_YIELD && s6_ok(&r, 0) && r.o.st == CM_ST_ERROR && s6_head(&r.o, "bios.lua:2: " CM_ABORT_TEXT)
          && h->marks == 0, "13c SOFT requested while idle and not cleared: raised before line 2's host call (F41)",
          "first resume %d; %s", st1, s6_show(&r, h, b, sizeof(b)));
    out_free(&r.o);
  }
}

/* 13f (HARD at entry), 13h (CLOSE stays), 13i (SOFT before the hook exists). */
static void test_s6_entry(host *h)
{
  static const char bios[] = "coroutine.yield('a')\nt.mark()\nerror('ran', 0)";
  s6res r;
  cm_machine *m;
  cm_buf ev = {0};
  static const char close_bios[] = "coroutine.yield('a')\nerror('ran', 0)";
  static const char loop_bios[] = "local i = 0 while true do i = i + 1 end";
  char b[1600], name[80];
  int first, st1, same, ab, sd;
  uint32_t word;
  long hk;
  ev_begin(&ev, 1, "e");
  for (first = 0; first < 2; first++) {
    size_t used;
    snprintf(name, sizeof(name), "13f HARD at entry, %s", first ? "on CM_NEW" : "while SUSPENDED");
    m = s6_begin(name, h, bios, sizeof(bios) - 1, 0, 10, &r);
    st1 = r.o.load_st != CM_ST_OK ? -1 : first ? CM_ST_YIELD : cm_resume(m, host_call, h, NULL, 0);
    cm_request(m, RH);
    used = cm_test_used(m);
    if (st1 == CM_ST_YIELD) r.o.st = cm_resume(m, host_call, h, ev.data, ev.len);
    same = cm_test_used(m) == used;
    s6_end(m, h, &r);
    check(st1 == CM_ST_YIELD && s6_ok(&r, 1) && r.o.st == CM_ST_ABORTED && same && h->marks == 0, name,
          "cm_test_used %s; %s", same ? "unchanged" : "changed", s6_show(&r, h, b, sizeof(b)));
    out_free(&r.o);
  }
  cb_free(&ev);

  m = s6_begin("13h CLOSE stays", h, close_bios, sizeof(close_bios) - 1, 0, 10, &r);
  st1 = r.o.load_st == CM_ST_OK ? cm_resume(m, host_call, h, NULL, 0) : -1;
  cm_request(m, RC);
  cm_request(m, 0);
  cm_request(m, RS);
  cm_test_abort(m, &ab, &sd, &word, &hk);
  if (st1 == CM_ST_YIELD) r.o.st = cm_resume(m, host_call, h, NULL, 0);
  s6_end(m, h, &r);
  check(st1 == CM_ST_YIELD && word == (RC | RS) && s6_ok(&r, 1) && r.o.st == CM_ST_ABORTED,
        "13h CLOSE, cm_request(0), cm_request(SOFT): the word is 0x5, the next resume is ABORTED at entry",
        "word 0x%x; %s", (unsigned)word, s6_show(&r, h, b, sizeof(b)));
  out_free(&r.o);

  m = s6_begin("13i SOFT before the hook", h, loop_bios, sizeof(loop_bios) - 1, RS, 10, &r);
  if (r.o.load_st == CM_ST_OK) s6_unit(m, h, NULL, 0, 0, &r);
  s6_end(m, h, &r);
  check(s6_ok(&r, 0) && r.o.st == CM_ST_ERROR && s6_head(&r.o, "bios.lua:1: " CM_ABORT_TEXT),
        "13i SOFT requested on CM_NEW before cm_load, then a loop", "%s", s6_show(&r, h, b, sizeof(b)));
  out_free(&r.o);
}

/* 13m: the Lua stack limit (D47, F52, F53). */
static void test_s6_stack(host *h)
{
  static const char window[] =
    "local K = %d\nlocal max, target = 0, math.huge\nlocal function g() while true do end end\n"
    "local function f(n)\n  max = n\n  if n >= target then\n    while true do pcall(g) end\n  end\n  f(n + 1)\nend\n"
    "pcall(f, 1)\ntarget = max - K\nlocal ok, e = pcall(f, 1)\nt.report(max)\nerror(tostring(e), 0)";
  static const char *const caps[3] = {"stkov_cap2_5_0.lua", "stkov_cap2_5_200.lua", "stkov_cap2_10_0.lua"};
  static const rstep soft30[1] = {{RS, 30, 1}};
  s6res r;
  cm_machine *m;
  char b[1600], f[200], first_bad[300] = "", text[700], name[120];
  char *bios;
  size_t len;
  int k, units = 0, st = -1, i, j, ab, early;

  /* The scan: one unit per k from 125 to 160, SOFT 30 ms after each gate. */
  bios = bios_file("stkov_scan.lua", &len);
  m = bios != NULL ? s6_begin("13m scan", h, bios, len, 0, 10, &r) : NULL;
  for (k = 125; m != NULL && r.o.load_st == CM_ST_OK && k <= 160; k++) {
    const char *want = k <= 154 ? " false bios.lua:5: " CM_ABORT_TEXT : " false bios.lua:9: too many results to unpack";
    char lead[16];
    size_t fl, wl = strlen(want);
    wd_arm("13m scan", m, 10);
    st = s6_unit(m, h, soft30, 1, 0, &r);
    filter_text(m, f, sizeof(f));
    fl = strlen(f);
    snprintf(lead, sizeof(lead), "%d lo=", k);
    if (st == CM_ST_YIELD && strncmp(f, lead, strlen(lead)) == 0 && fl >= wl && strcmp(f + fl - wl, want) == 0)
      units++;
    else if (first_bad[0] == '\0') snprintf(first_bad, sizeof(first_bad), "; first other: k %d, %s \"%s\"", k,
                                            st_name(st), f);
    if (st != CM_ST_YIELD) break;
    cm_request(m, 0);
  }
  if (st == CM_ST_YIELD) s6_unit(m, h, NULL, 0, 0, &r);
  s6_end(m, h, &r);
  check(bios != NULL && units == 36 && s6_ok(&r, 0) && r.o.st == CM_ST_RETURNED,
        "13m scan: k 125-154 \"bios.lua:5: Too long without yielding\", 155-160 \"too many results to unpack\"",
        "%s%d of 36 units as expected%s; then %s", bios != NULL ? "" : "no bios file; ", units, first_bad,
        st_name(r.o.st));
  out_free(&r.o);
  free(bios);

  /* No host call in the window: HARD 500 ms after the start, and CLOSE (HARD|CLOSE sets CLOSE only). */
  for (j = 0; j < 2; j++) {
    for (k = 3; k <= 9; k++) {
      s6case c;
      memset(&c, 0, sizeof(c));
      snprintf(name, sizeof(name), "13m no host call in the window: K=%d, %s", k, j ? "HARD|CLOSE" : "HARD");
      snprintf(text, sizeof(text), window, k);
      c.name = name;
      c.s[0].bits = j ? RH | RC : RH;
      c.s[0].ms = 500;
      c.st = CM_ST_ABORTED;
      c.heq = 1;
      c.rep = "";
      s6_check(&c, h, text, strlen(text));
    }
  }

  /* Regular hooks in the window, no request. */
  bios = bios_file("stkov_interp_5.lua", &len);
  if (bios != NULL) {
    s6_run("13m regular hooks", h, bios, len, NULL, 0, 0, 0, 10, &r);
    check(s6_ok(&r, 0) && r.o.st == CM_ST_RETURNED && strstr(h->replog, " / 1 1 ") != NULL &&
          strstr(h->replog, " / 2 0 0 ") != NULL && strstr(h->replog, "too many results to unpack") != NULL,
          "13m regular hooks at kmax - 5, no request: the pcall returns true, then kmax + 20 is not reached",
          "%s", s6_show(&r, h, b, sizeof(b)));
    out_free(&r.o);
  } else {
    check(0, "13m regular hooks at kmax - 5, no request", "cannot read stkov_interp_5.lua");
  }
  free(bios);

  /* The cap: SOFT|HARD 100 ms after the gate, 10 runs of each file. */
  for (i = 0; i < 3; i++) {
    static const rstep sh[1] = {{RS | RH, 100, 1}};
    bios = bios_file(caps[i], &len);
    first_bad[0] = '\0';
    ab = early = 0;
    for (j = 0; bios != NULL && j < 10; j++) {
      snprintf(name, sizeof(name), "13m the cap: %s", caps[i]);
      s6_run(name, h, bios, len, sh, 1, 0, 0, 10, &r);
      early += h->marks > 0;
      if (s6_ok(&r, 0) && r.o.st == CM_ST_ABORTED && h->marks_ab == 0) ab++;
      else if (first_bad[0] == '\0') snprintf(first_bad, sizeof(first_bad), "; first other: %s",
                                              s6_show(&r, h, b, sizeof(b)));
      if (j == 0) snprintf(text, sizeof(text), "; run 1: %s", s6_show(&r, h, b, sizeof(b)));
      out_free(&r.o);
    }
    snprintf(name, sizeof(name), "13m the cap: %s, SOFT|HARD 100 ms after the gate, 10 runs", caps[i]);
    /* With the cap at the bytes in use, a regular hook in the window can fail to grow the stack first: the pcall
    ** then returns "not enough memory", and the abort comes in the bios's last spin() (F53).
    */
    check(bios != NULL && ab == 10, name, "%d of 10 ABORTED, %d with the window's pcall returned before the "
          "request%s%s", ab, early, first_bad, bios != NULL ? text : "");
    free(bios);
  }
}

/* 13o: one request at the boundary depth (F52); each K is judged by the number of t.req calls. */
static void test_s6_boundary(host *h)
{
  static const char fmt[] =
    "local K = %d\nlocal max, target, sent = 0, math.huge, false\nlocal function f(n)\n  max = n\n"
    "  if n == target then t.req(2) sent = true end\n  f(n + 1)\nend\npcall(f, 1)\ntarget = max - K\npcall(f, 1)\n"
    "if not sent then error(\"not reached\", 0) end\nt.mark()\nerror(\"not stopped\", 0)";
  char bios[600], d[1200] = "";
  int k, aborted = 0, bad = 0;
  size_t at = 0;
  for (k = 4; k <= 12; k++) {
    s6res r;
    int good;
    snprintf(bios, sizeof(bios), fmt, k);
    s6_run("13o one request at the boundary depth", h, bios, strlen(bios), NULL, 0, 0, 0, 10, &r);
    if (h->reqs == 0) good = s6_ok(&r, 0) && r.o.st == CM_ST_ERROR && s6_head(&r.o, "not reached");
    else good = h->reqs == 1 && s6_ok(&r, 0) && r.o.st == CM_ST_ABORTED && h->marks == 0 && r.ms < 100;
    aborted += good && r.o.st == CM_ST_ABORTED;
    bad += !good;
    if (at < sizeof(d))
      at += (size_t)snprintf(d + at, sizeof(d) - at, "%sK=%d %s%s (t.req %ld, marks %d)", k > 4 ? "; " : "", k,
                             st_name(r.o.st), good ? "" : " UNEXPECTED", h->reqs, h->marks);
    out_free(&r.o);
  }
  check(bad == 0 && aborted > 0, "13o one t.req(2) at the boundary depth, K 4-12: no K hangs, at least one ABORTED",
        "%s", d);
}

static void test_aborts(void)
{
  host h;
  host_init(&h);
  test_s6_hook();
  test_s6_units(&h);
  test_s6_entry(&h);
  test_s6_table(&h);
  test_s6_stack(&h);
  test_s6_boundary(&h);
  host_done(&h);
}

/* -- 14. Requests under load (S6a) ---------------------------------------------------------- */

typedef struct racer {
  cm_machine *m;
  host *h;
  uint32_t mask;               /* RS: bits from {0, SOFT}; 7: from 0 to 7 */
  uint64_t seed;
  long sent;
  int stop;                    /* __atomic */
} racer;

/* After the first gate, cm_request with random bits in a tight loop until stop. */
static void racer_main(void *p)
{
  racer *x = (racer *)p;
  while (__atomic_load_n(&x->h->ngate, __ATOMIC_SEQ_CST) < 1) {
    if (__atomic_load_n(&x->stop, __ATOMIC_SEQ_CST)) return;
    thr_yield();
  }
  while (!__atomic_load_n(&x->stop, __ATOMIC_SEQ_CST)) {
    cm_request(x->m, (uint32_t)rnd(&x->seed) & x->mask);
    x->sent++;
  }
}

static void test_requests_under_load(void)
{
  static const char soft_bios[] =
    "while true do local ok, e = pcall(function() t.gate() while true do end end) coroutine.yield(e) end";
  static const char race_bios[] =
    "while true do pcall(function() t.gate() while true do local x = 0 while x < 1e5 do x = x + 1 end "
    "coroutine.yield() end end) end";
  host h;
  s6res r;
  cm_machine *m;
  char b[1600], first_bad[1700] = "";
  uint64_t rs = UINT64_C(88172645463325252);
  double worst = 0;
  int i, st = -1, units = 0, ab = 0, atentry = 0, other = 0, yields = 0;
  racer x;
  thr_box tb;
  thr_t t;
  host_init(&h);

  /* 2,000 soft-abort units, each request 0-2 ms after the unit's gate, cm_request(0) between units. */
  m = s6_begin("14 soft units", &h, soft_bios, sizeof(soft_bios) - 1, 0, 10, &r);
  for (i = 0; i < 2000 && r.o.load_st == CM_ST_OK; i++) {
    rstep s;
    s.bits = RS; s.ms = (double)(rnd(&rs) % 3); s.gate = 1;
    wd_arm("14 soft units", m, 10);
    st = s6_unit(m, &h, &s, 1, 0, &r);
    if (st != CM_ST_YIELD) break;
    if (r.t_ret - r.sent[0] > worst) worst = r.t_ret - r.sent[0];
    units++;
    cm_request(m, 0);
  }
  s6_end(m, &h, &r);
  check(units == 2000 && s6_ok(&r, 0), "14 2,000 soft-abort units against a compiled loop: every unit YIELDs",
        "%d units YIELDed, worst request to return %.3f ms; last: %s", units, worst, s6_show(&r, &h, b, sizeof(b)));
  out_free(&r.o);

  /* 300 machines, HARD 0-3 ms after a random start, some before cm_resume. */
  worst = 0;
  for (i = 0; i < 300; i++) {
    uint64_t u = rnd(&rs);
    rstep s;
    reqr q;
    int started;
    double t0;
    s.bits = RH; s.ms = (double)(u % 4); s.gate = 0;
    m = s6_begin("14 300 machines with HARD", &h, B_PCALL_LOOP, sizeof(B_PCALL_LOOP) - 1, 0, 10, &r);
    if (m == NULL || r.o.load_st != CM_ST_OK) { other++; s6_end(m, &h, &r); out_free(&r.o); continue; }
    memset(&q, 0, sizeof(q));
    q.m = m; q.h = &h; q.s = &s; q.n = 1;
    tb.fn = req_main; tb.arg = &q;
    q.t0 = now_ms();
    started = thr_start(&t, &tb);
    if (u & 16) sleep_ms(1);
    t0 = now_ms();
    r.o.st = st = cm_resume(m, host_call, &h, NULL, 0);
    r.t_ret = now_ms();
    __atomic_store_n(&q.done, 1, __ATOMIC_SEQ_CST);
    if (started) thr_join(t);
    s6_end(m, &h, &r);
    if (st == CM_ST_ABORTED && s6_ok(&r, r.aborting == 0)) {
      ab++;
      if (q.sent[0] > 0 && q.sent[0] < t0) atentry++;
      else if (q.sent[0] > 0 && r.t_ret - q.sent[0] > worst) worst = r.t_ret - q.sent[0];
    } else {
      other++;
      if (first_bad[0] == '\0') snprintf(first_bad, sizeof(first_bad), "; first other: %s",
                                         s6_show(&r, &h, b, sizeof(b)));
    }
    out_free(&r.o);
  }
  check(ab == 300, "14 300 machines, HARD 0-3 ms after a random start: every one ABORTED",
        "%d ABORTED (%d requested before cm_resume began), %d other, worst request to return %.3f ms (of those "
        "requested after it)%s", ab, atentry,
        other, worst, first_bad);

  /* Racing requests, SOFT only: one machine, a thread sends random bits from {0, SOFT} in a tight loop. */
  first_bad[0] = '\0';
  m = s6_begin("14 racing requests, SOFT only", &h, race_bios, sizeof(race_bios) - 1, 0, 10, &r);
  memset(&x, 0, sizeof(x));
  x.m = m; x.h = &h; x.mask = RS; x.seed = UINT64_C(0x2545F4914F6CDD1D);
  tb.fn = racer_main; tb.arg = &x;
  if (m != NULL && r.o.load_st == CM_ST_OK && thr_start(&t, &tb)) {
    for (i = 0, yields = 0; i < 1000; i++) {
      wd_arm("14 racing requests, SOFT only", m, 10);
      r.o.st = st = cm_resume(m, host_call, &h, NULL, 0);
      if (st != CM_ST_YIELD) break;
      yields++;
    }
    __atomic_store_n(&x.stop, 1, __ATOMIC_SEQ_CST);
    thr_join(t);
  }
  s6_end(m, &h, &r);
  check(yields == 1000 && s6_ok(&r, 0), "14 racing requests, SOFT only: 1,000 units on one machine, every one YIELDs",
        "%d YIELDs, %ld requests; last: %s", yields, x.sent, s6_show(&r, &h, b, sizeof(b)));
  out_free(&r.o);

  /* Racing requests, all bits: 300 units on fresh machines; the requester is joined before cm_free (I15). */
  yields = ab = other = 0;
  for (i = 0; i < 300; i++) {
    m = s6_begin("14 racing requests, all bits", &h, race_bios, sizeof(race_bios) - 1, 0, 10, &r);
    memset(&x, 0, sizeof(x));
    x.m = m; x.h = &h; x.mask = RS | RH | RC; x.seed = rnd(&rs) | 1;
    tb.fn = racer_main; tb.arg = &x;
    st = -1;
    if (m != NULL && r.o.load_st == CM_ST_OK && thr_start(&t, &tb)) {
      r.o.st = st = cm_resume(m, host_call, &h, NULL, 0);
      __atomic_store_n(&x.stop, 1, __ATOMIC_SEQ_CST);
      thr_join(t);
    }
    s6_end(m, &h, &r);
    if ((st == CM_ST_YIELD || st == CM_ST_ABORTED) && s6_ok(&r, 0)) {
      if (st == CM_ST_YIELD) yields++; else ab++;
    } else {
      other++;
      if (first_bad[0] == '\0') snprintf(first_bad, sizeof(first_bad), "; first other: %s",
                                         s6_show(&r, &h, b, sizeof(b)));
    }
    out_free(&r.o);
  }
  check(other == 0, "14 racing requests, all bits: 300 units on fresh machines, each YIELD or ABORTED",
        "%d YIELD, %d ABORTED, %d other%s", yields, ab, other, first_bad);
  host_done(&h);
}

/* -- Main ---------------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
  int smoke = argc > 1 && strcmp(argv[1], "--smoke") == 0;
  host h;
  outcome o;
  char b[600];

  setvbuf(stdout, NULL, _IOLBF, 4096);
  build_spec();
  printf("machine_test: CCLJ_ABI %d, %d host functions, spec %lu bytes%s\n", CCLJ_ABI, g_nfn,
         (unsigned long)g_spec.len, smoke ? " (smoke)" : "");
  host_init(&h);
  run(&h, G1_BIOS, &o);
  check(o.load_st == CM_ST_OK && o.st == CM_ST_ERROR && msg_is(&o, G1_MSG) && o.free_st == CM_ST_OK,
        "smoke: the G1 bios end to end", "load %d resume %d free %d \"%s\"", o.load_st, o.st, o.free_st,
        show(&o, b, sizeof(b)));
  out_free(&o);
  host_done(&h);
  if (!smoke) {
    test_allow_lists();
    test_load();
    test_spec_fuzz(100000);
    test_resume();
    test_errors();
    test_host();
    test_reply_fuzz(100000, 100000);
    test_oom();
    test_reentry();
    test_threads();
    test_events();
    test_event_fuzz(100000);
    test_aborts();
    test_requests_under_load();
  }
  if (!smoke) {
    check(g_tb_leaks == 0 && g_cotop_errors == 0 && g_tb_badline == 0, "all: no traceback of any test has \"0x\", "
          "\"[builtin\" or a line number below 1, or changed lua_gettop(co)",
          "%ld tracebacks: %ld with an address or builtin name, %ld with a line below 1, %ld changed the top",
          g_cotop_runs, g_tb_leaks, g_tb_badline, g_cotop_errors);
    check(g_acct_checks > 1000 && g_acct_bad == 0, "all: after every load and resume, the cap counted what LuaJIT "
          "counts", "%ld of %ld checks differ%s%s", g_acct_bad, g_acct_checks, g_acct_first[0] ? "; first: " : "",
          g_acct_first);
  }
  cb_free(&g_spec);
  printf("machine_test: %d checks, %d failed\n", n_checks, n_failed);
  return n_failed ? 1 : 0;
}
