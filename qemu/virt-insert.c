    /* BLEPKT_LAB_BEGIN: local teaching machine, not upstream-migratable. */
    {
        const uint64_t blepkt_base = 0x0b000000;
        const uint64_t blepkt_size = 0x1000;
        const int blepkt_spi = 15;
        DeviceState *bp = qdev_new("blepkt-mmio");
        SysBusDevice *sb = SYS_BUS_DEVICE(bp);
        MachineState *bp_ms = MACHINE(vms);
        const char *bp_node = "/blepkt@b000000";

        sysbus_realize_and_unref(sb, &error_fatal);
        sysbus_mmio_map(sb, 0, blepkt_base);
        sysbus_connect_irq(sb, 0, qdev_get_gpio_in(vms->gic, blepkt_spi));

        qemu_fdt_add_subnode(bp_ms->fdt, bp_node);
        qemu_fdt_setprop_string(bp_ms->fdt, bp_node, "compatible",
                                "example,blepkt-v1");
        qemu_fdt_setprop_sized_cells(bp_ms->fdt, bp_node, "reg",
                                     2, blepkt_base, 2, blepkt_size);
        qemu_fdt_setprop_cell(bp_ms->fdt, bp_node, "interrupt-parent",
                              vms->gic_phandle);
        qemu_fdt_setprop_cells(bp_ms->fdt, bp_node, "interrupts",
                               0, blepkt_spi, 4); /* GIC SPI, level high */
    }
    /* BLEPKT_LAB_END */
