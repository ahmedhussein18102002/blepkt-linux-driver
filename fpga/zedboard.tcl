# Vivado batch starter for ZedBoard / Zynq-7000. Requires installed board file.
# Use a dedicated output directory; validate BD, address and IRQ before boot.
set root [file normalize [file join [file dirname [info script]] ..]]
if {![info exists ::env(BOARD_PART)]} {error "Set BOARD_PART to your installed ZedBoard board part"}
set part $::env(BOARD_PART)
if {[llength [get_board_parts -quiet $part]] != 1} {error "Board part not installed: $part"}
create_project blepkt_zed [file join $root build vivado] -part xc7z020clg484-1
set_property board_part $part [current_project]
add_files [list [file join $root rtl blepkt_core.v] [file join $root rtl blepkt_axi_lite.v]]
update_compile_order -fileset sources_1
create_bd_design design_1
set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7:* ps7]
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} $ps
set_property -dict [list CONFIG.PCW_USE_M_AXI_GP0 {1} CONFIG.PCW_USE_FABRIC_INTERRUPT {1} CONFIG.PCW_IRQ_F2P_INTR {1} CONFIG.PCW_IRQ_F2P_MODE {DIRECT} CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ {100}] $ps
create_bd_cell -type module -reference blepkt_axi_lite blepkt
set ic [create_bd_cell -type ip -vlnv xilinx.com:ip:axi_interconnect:* axi_ic]
set_property -dict [list CONFIG.NUM_SI {1} CONFIG.NUM_MI {1}] $ic
set rst [create_bd_cell -type ip -vlnv xilinx.com:ip:proc_sys_reset:* resets]
set_property CONFIG.C_EXT_RESET_HIGH 0 $rst
set hi [create_bd_cell -type ip -vlnv xilinx.com:ip:xlconstant:* one]
set_property CONFIG.CONST_VAL 1 $hi
set lo [create_bd_cell -type ip -vlnv xilinx.com:ip:xlconstant:* zero]
set_property CONFIG.CONST_VAL 0 $lo
connect_bd_intf_net [get_bd_intf_pins ps7/M_AXI_GP0] [get_bd_intf_pins axi_ic/S00_AXI]
connect_bd_intf_net [get_bd_intf_pins axi_ic/M00_AXI] [get_bd_intf_pins blepkt/S_AXI]
connect_bd_net [get_bd_pins ps7/FCLK_CLK0] [get_bd_pins ps7/M_AXI_GP0_ACLK] [get_bd_pins resets/slowest_sync_clk] [get_bd_pins axi_ic/ACLK] [get_bd_pins axi_ic/S00_ACLK] [get_bd_pins axi_ic/M00_ACLK] [get_bd_pins blepkt/s_axi_aclk]
connect_bd_net [get_bd_pins ps7/FCLK_RESET0_N] [get_bd_pins resets/ext_reset_in]
connect_bd_net [get_bd_pins one/dout] [get_bd_pins resets/dcm_locked]
connect_bd_net [get_bd_pins zero/dout] [get_bd_pins resets/aux_reset_in] [get_bd_pins resets/mb_debug_sys_rst]
connect_bd_net [get_bd_pins resets/interconnect_aresetn] [get_bd_pins axi_ic/ARESETN]
connect_bd_net [get_bd_pins resets/peripheral_aresetn] [get_bd_pins axi_ic/S00_ARESETN] [get_bd_pins axi_ic/M00_ARESETN] [get_bd_pins blepkt/s_axi_aresetn]
# A single DIRECT interrupt goes to IRQ_F2P[0], GIC INTID 61.
connect_bd_net [get_bd_pins blepkt/irq] [get_bd_pins ps7/IRQ_F2P]
set seg [get_bd_addr_segs -of_objects [get_bd_intf_pins blepkt/S_AXI]]
if {[llength $seg] != 1} {error "Expected one inferred S_AXI address segment; package IP or assign manually"}
assign_bd_address -offset 0x43C00000 -range 4K -target_address_space [get_bd_addr_spaces ps7/Data] $seg -force
validate_bd_design
save_bd_design
set bd [get_files design_1.bd]
generate_target all $bd
set wrapper [make_wrapper -files $bd -top]
add_files -norecurse $wrapper
set_property top design_1_wrapper [current_fileset]
update_compile_order -fileset sources_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} {error "Implementation failed"}
open_run impl_1
report_timing_summary -file [file join $root build fpga_timing.txt]
report_utilization -file [file join $root build fpga_utilization.txt]
write_hw_platform -fixed -include_bit -force -file [file join $root build blepkt_zed.xsa]
