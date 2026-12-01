#include "i2c_recovery.h"
int i2c_recover_locked(const i2c_recovery_io_t *io) {
    io->sda(io->ctx, 1); io->scl(io->ctx, 1); io->delay(io->ctx);
    if (!io->read_scl(io->ctx)) return 0;
    for (unsigned i = 0; i < 9 && !io->read_sda(io->ctx); ++i) {
        io->scl(io->ctx, 0); io->delay(io->ctx);
        io->scl(io->ctx, 1); io->delay(io->ctx);
        if (!io->read_scl(io->ctx)) return 0;
    }
    /* SDA rises while SCL is high: STOP. */
    io->scl(io->ctx, 0); io->sda(io->ctx, 0); io->delay(io->ctx);
    io->scl(io->ctx, 1); io->delay(io->ctx);
    if (!io->read_scl(io->ctx)) { io->sda(io->ctx, 1); return 0; }
    io->sda(io->ctx, 1); io->delay(io->ctx);
    return io->read_scl(io->ctx) && io->read_sda(io->ctx);
}
