#include "i2c_recovery.h"
#include <assert.h>
typedef struct { int sda, scl, stuck_sda, stuck_scl, pulses, lock; } mock_t;
static void sda(void *v,int high) { mock_t *m=v; assert(m->lock); m->sda=high; }
static void scl(void *v,int high) { mock_t *m=v; assert(m->lock); if (high && !m->scl) ++m->pulses; m->scl=high; }
static int rsda(void *v) { mock_t *m=v; assert(m->lock); return m->sda && (!m->stuck_sda || m->pulses >= m->stuck_sda); }
static int rscl(void *v) { mock_t *m=v; assert(m->lock); return m->scl && !m->stuck_scl; }
static void delay(void *v) { assert(((mock_t *)v)->lock); }
static int run(mock_t *m) { i2c_recovery_io_t io={m,sda,scl,rsda,rscl,delay}; m->lock=1; int r=i2c_recover_locked(&io); m->lock=0; return r; }
int main(void) {
    mock_t recovered={1,1,3,0,0,0}; assert(run(&recovered)); assert(recovered.pulses==4);
    mock_t sda_low={1,1,99,0,0,0}; assert(!run(&sda_low)); assert(sda_low.pulses==10);
    mock_t scl_low={1,1,0,1,0,0}; assert(!run(&scl_low)); assert(scl_low.pulses==0);
    return 0;
}
