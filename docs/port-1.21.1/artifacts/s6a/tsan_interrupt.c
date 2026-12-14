/* S6a.md section 6.1, item 15: the racing requests of Tier 0 item 14 under ThreadSanitizer. machine.c and this file
** are instrumented, libluajit.a is not, so TSan sees their accesses to the machine but not the VM's (F64).
** Rule 1: one machine; from its first t.gate() on, a requester thread sends random bits from {0, SOFT} in a tight
** loop while the owner runs 2,000 units. Every unit YIELDs.
** Rule 2: 300 units, each on a fresh machine with a fresh requester that sends random bits from 0 to 7 from the
** unit's first t.gate() on. The requester is stopped and joined before cm_free (I15). Each unit gives YIELD or ABORTED.
** Any other result fails, INTERNAL included, and so does a rule in which no request was sent (or, in rule 1, no
** soft abort caught). Built and run by ubuntu-tsan.sh, with -DCCLJ_TEST -fsanitize=thread.
*/
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cclj_machine.h"

static const unsigned char SPEC[] = {1, 0, 0, 0,   1, 0, 0, 0,   1, 0, 0, 0, 't',   0,   1, 0, 0, 0,
                                     4, 0, 0, 0, 'g', 'a', 't', 'e',   0};
/* Item 14's bios: the yield sits inside the pcall, so a SOFT is caught wherever it lands. */
static const char BIOS[] =
  "while true do pcall(function() t.gate() while true do local x = 0 while x < 1e5 do x = x + 1 end "
  "coroutine.yield() end end) end";

typedef struct racer {
  cm_machine *m;
  uint32_t mask;
  uint64_t seed;
  long sent;
  int stop;                    /* __atomic */
} racer;

static int gates;              /* __atomic: t.gate() calls on the current machine */

static uint64_t rnd(uint64_t *s)   /* xorshift64*, as in machine_test.c */
{
  uint64_t x = *s;
  x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
  *s = x;
  return x * UINT64_C(0x2545f4914f6cdd1d);
}

static int host(void *h, uint32_t fn, const cm_buf *req, cm_buf *rep)
{
  (void)h; (void)fn; (void)req;
  if (rep->cap < 5) {
    unsigned char *p = realloc(rep->data, 5);
    if (p == NULL) return CM_HOST_E_NOMEM;
    rep->data = p;
    rep->cap = 5;
  }
  memset(rep->data, 0, 5);   /* VALUES, no values */
  rep->len = 5;
  __atomic_add_fetch(&gates, 1, __ATOMIC_SEQ_CST);
  return CM_HOST_OK;
}

static void *racer_main(void *p)
{
  racer *x = (racer *)p;
  while (__atomic_load_n(&gates, __ATOMIC_SEQ_CST) < 1) {
    if (__atomic_load_n(&x->stop, __ATOMIC_SEQ_CST)) return NULL;
    sched_yield();
  }
  while (!__atomic_load_n(&x->stop, __ATOMIC_SEQ_CST)) {
    cm_request(x->m, (uint32_t)rnd(&x->seed) & x->mask);
    x->sent++;
  }
  return NULL;
}

/* A fresh machine with the bios loaded and its requester started, or NULL. */
static cm_machine *begin(pthread_t *t, racer *x, uint32_t mask, uint64_t seed)
{
  cm_machine *m = cm_new((size_t)64 << 20, UINT64_C(0x9e3779b97f4a7c15));
  if (m == NULL) return NULL;
  __atomic_store_n(&gates, 0, __ATOMIC_SEQ_CST);
  memset(x, 0, sizeof(*x));
  x->m = m; x->mask = mask; x->seed = seed;
  if (cm_load(m, SPEC, sizeof(SPEC), (const unsigned char *)BIOS, strlen(BIOS)) != CM_ST_OK ||
      pthread_create(t, NULL, racer_main, x) != 0) {
    cm_free(m);
    return NULL;
  }
  return m;
}

static void stop(pthread_t t, racer *x)
{
  __atomic_store_n(&x->stop, 1, __ATOMIC_SEQ_CST);
  pthread_join(t, NULL);
}

static void show(const char *rule, int unit, cm_machine *m, int st)
{
  size_t len, tb;
  const unsigned char *msg = cm_message(m, &len, &tb);
  printf("%s, unit %d: status %d, message \"%.*s\"\n", rule, unit, st, (int)(len > 200 ? 200 : len),
         (const char *)msg);
}

int main(void)
{
  uint64_t rs = UINT64_C(88172645463325252);
  cm_machine *m;
  pthread_t t;
  racer x;
  long sent = 0;
  int i, st = -1, yields = 0, ab = 0, other = 0, caught, ok1, ok2;

  m = begin(&t, &x, CM_RQ_SOFT, UINT64_C(0x2545F4914F6CDD1D));
  if (m == NULL) { puts("rule 1: setup failed"); return 1; }
  for (i = 0; i < 2000; i++) {
    st = cm_resume(m, host, NULL, NULL, 0);
    if (st != CM_ST_YIELD) break;
    yields++;
  }
  stop(t, &x);
  if (st != CM_ST_YIELD) show("rule 1", i, m, st);
  /* Each caught soft abort ends the pcall, and the next one calls t.gate() again. Requests sent and soft aborts
  ** caught show that the race took place. */
  caught = __atomic_load_n(&gates, __ATOMIC_SEQ_CST) - 1;
  ok1 = cm_free(m) == CM_ST_OK && yields == 2000 && x.sent > 0 && caught > 0;
  printf("rule 1 (SOFT only, one machine): %d YIELDs of 2000, %d soft aborts caught, %ld requests: %s\n", yields,
         caught, x.sent, ok1 ? "OK" : "FAILED");

  yields = 0;
  for (i = 0; i < 300; i++) {
    m = begin(&t, &x, CM_RQ_ALL, rnd(&rs) | 1);
    if (m == NULL) { puts("rule 2: setup failed"); return 1; }
    st = cm_resume(m, host, NULL, NULL, 0);
    stop(t, &x);   /* before cm_free: the contract forbids an overlap (I15) */
    sent += x.sent;
    if (st == CM_ST_YIELD) yields++;
    else if (st == CM_ST_ABORTED) ab++;
    else if (other++ == 0) show("rule 2", i, m, st);
    if (cm_free(m) != CM_ST_OK) other++;
  }
  ok2 = other == 0 && sent > 0;
  printf("rule 2 (all bits, fresh machines): %d YIELD, %d ABORTED, %d other of 300, %ld requests: %s\n", yields, ab,
         other, sent, ok2 ? "OK" : "FAILED");
  printf("tsan_interrupt: %s\n", ok1 && ok2 ? "rules OK" : "FAILED");
  return ok1 && ok2 ? 0 : 1;
}
