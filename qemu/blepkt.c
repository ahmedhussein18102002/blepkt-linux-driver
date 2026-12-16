// SPDX-License-Identifier: GPL-2.0-or-later
/* QEMU 9.2 SysBus adapter. Behavioral model, not RTL co-simulation. */
#include "qemu/osdep.h"
#include "hw/sysbus.h"
#include "hw/irq.h"
#include "qemu/timer.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "blepkt_model/reg_model.h"

#define TYPE_BLEPKT_MMIO "blepkt-mmio"
OBJECT_DECLARE_SIMPLE_TYPE(BlepktState, BLEPKT_MMIO)

struct BlepktState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    qemu_irq irq;
    QEMUTimer *timer;
    struct bp_regs regs;
};

static void blepkt_update_irq(BlepktState *s)
{
    qemu_set_irq(s->irq, bp_regs_irq(&s->regs));
}

static void blepkt_finish(void *opaque)
{
    BlepktState *s = opaque;
    bp_regs_finish(&s->regs);
    blepkt_update_irq(s);
}

static uint64_t blepkt_read(void *opaque, hwaddr addr, unsigned size)
{
    BlepktState *s = opaque;
    return bp_regs_read(&s->regs, addr);
}

static void blepkt_write(void *opaque, hwaddr addr, uint64_t value, unsigned size)
{
    BlepktState *s = opaque;

    if (addr == BP_CONTROL && (value & BP_RESET)) {
        timer_del(s->timer);
    }
    if (bp_regs_write(&s->regs, addr, value)) {
        /* Virtual time gives guest software a real asynchronous event. */
        timer_mod(s->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + 100000);
    }
    blepkt_update_irq(s);
}

static const MemoryRegionOps blepkt_ops = {
    .read = blepkt_read,
    .write = blepkt_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
};

static void blepkt_reset(DeviceState *dev)
{
    BlepktState *s = BLEPKT_MMIO(dev);
    timer_del(s->timer);
    bp_regs_reset(&s->regs);
    blepkt_update_irq(s);
}

static void blepkt_init(Object *obj)
{
    BlepktState *s = BLEPKT_MMIO(obj);
    memory_region_init_io(&s->mmio, obj, &blepkt_ops, s, TYPE_BLEPKT_MMIO, BP_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(s), &s->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(s), &s->irq);
    s->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, blepkt_finish, s);
    bp_regs_reset(&s->regs);
}

static void blepkt_finalize(Object *obj)
{
    BlepktState *s = BLEPKT_MMIO(obj);
    timer_free(s->timer);
}

/* Deliberately not migration-compatible with stock machines. */
static const VMStateDescription blepkt_vmstate = {
    .name = TYPE_BLEPKT_MMIO,
    .unmigratable = 1,
};

static void blepkt_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->desc = "Educational BLE packet accelerator";
    dc->user_creatable = false;
    dc->vmsd = &blepkt_vmstate;
    device_class_set_legacy_reset(dc, blepkt_reset);
}

static const TypeInfo blepkt_type = {
    .name = TYPE_BLEPKT_MMIO,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(BlepktState),
    .instance_init = blepkt_init,
    .instance_finalize = blepkt_finalize,
    .class_init = blepkt_class_init,
};
static void blepkt_register_types(void)
{
    type_register_static(&blepkt_type);
}
type_init(blepkt_register_types);
