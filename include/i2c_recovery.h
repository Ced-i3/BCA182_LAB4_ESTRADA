#ifndef I2C_RECOVERY_H
#define I2C_RECOVERY_H
typedef struct {
    void *ctx;
    void (*sda)(void *, int);
    void (*scl)(void *, int);
    int (*read_sda)(void *);
    int (*read_scl)(void *);
    void (*delay)(void *);
} i2c_recovery_io_t;
/* Caller must own the bus mutex; 1 means both lines released. */
int i2c_recover_locked(const i2c_recovery_io_t *io);
#endif
