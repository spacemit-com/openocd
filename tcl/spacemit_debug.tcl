# SPDX-License-Identifier: GPL-2.0-or-later
# SpacemiT K1 debug helpers
# All reads use DMI abstract commands directly, so these work even before
# target examine completes (e.g. inside a halt-fail event handler).

# ---------------------------------------------------------------------------
# Register number constants (RISC-V Debug Spec GDB regno)
#   GPR x0-x31 : regno 0-31
#   CSR N      : regno 65 + N   (GDB_REGNO_CSR0 = 65)
# ---------------------------------------------------------------------------

# Read any register by GDB regno via abstract command (no reg cache needed).
# GDB regno ranges (matching OpenOCD riscv013_access_register_command):
#   GPR x0-x31  : GDB regno 0-31  → abstract 0x1000+N
#   FPR f0-f31  : GDB regno 33-64 → abstract 0x1020+(N-33)
#   CSR 0-4095  : GDB regno 65+N  → abstract N
lappend _telnet_autocomplete_skip read_reg_raw
proc read_reg_raw {gdb_regno {bits 64}} {
    set aarsize [expr {$bits == 32 ? 2 : 3}]
    if {$gdb_regno <= 31} {
        set regno_field [expr {0x1000 + $gdb_regno}]
    } elseif {$gdb_regno >= 33 && $gdb_regno <= 64} {
        set regno_field [expr {0x1020 + $gdb_regno - 33}]
    } elseif {$gdb_regno >= 65} {
        set regno_field [expr {$gdb_regno - 65}]
    } else {
        error "unsupported GDB regno $gdb_regno"
    }
    # AC_ACCESS_REGISTER: cmdtype=0, aarsize, transfer=1, write=0
    set cmd [expr {($aarsize << 20) | (1 << 17) | $regno_field}]
    # Clear any previous cmderr first (write 1s to bits [10:8])
    riscv dm_write 0x16 [expr {7 << 8}]
    riscv dm_write 0x17 $cmd
    # Poll ABSTRACTCS (0x16) until busy=0
    set acs 0
    for {set i 0} {$i < 256} {incr i} {
        set acs [riscv dm_read 0x16]
        if {!(($acs >> 12) & 1)} break
    }
    # Check cmderr bits [10:8]
    set cmderr [expr {($acs >> 8) & 7}]
    if {$cmderr != 0} {
        error "abstract cmd failed: cmderr=$cmderr regno=$gdb_regno"
    }
    set lo [riscv dm_read 0x04]
    if {$bits == 64} {
        set hi [riscv dm_read 0x05]
        return [expr {($hi << 32) | $lo}]
    }
    return $lo
}

# Convenience wrapper: read a CSR by address (0-4095)
lappend _telnet_autocomplete_skip read_csr_raw
proc read_csr_raw {csr_addr {bits 64}} {
    return [read_reg_raw [expr {65 + $csr_addr}] $bits]
}

# GPR list: {name xnum} - all GPRs are XLEN-bit (64-bit on RV64)
set _RISCV_GPRS {
    ra  1   sp  2   gp  3   tp  4
    t0  5   t1  6   t2  7   fp  8   s1  9
    a0 10   a1 11   a2 12   a3 13   a4 14   a5 15   a6 16   a7 17
    s2 18   s3 19   s4 20   s5 21   s6 22   s7 23   s8 24   s9 25   s10 26   s11 27
    t3 28   t4 29   t5 30   t6 31
}

# CSR list: {name csr_addr} - default 64-bit unless listed in _RISCV_CSR32
set _RISCV_CSRS {
    mhartid  0xf14   dcsr     0x7b0   dpc      0x7b1
    sstatus  0x100   stvec    0x105   sepc     0x141   scause   0x142   stval    0x143
    vsstatus 0x200   vstvec   0x205   vsepc    0x241   vscause  0x242   vstval   0x243
    mstatus  0x300   mtvec    0x305   mepc     0x341   mcause   0x342   mtval    0x343
}

# CSRs that are 32-bit (exceptions to the default 64-bit)
set _RISCV_CSR32 { dcsr }

proc dbginfo {{target_name ""}} {
    global _RISCV_GPRS _RISCV_CSRS _RISCV_CSR32
    if {$target_name ne ""} { targets $target_name }

    echo "===== RISC-V General Purpose Registers"
    foreach {rname xnum} $_RISCV_GPRS {
        if {[catch {
            set val [read_reg_raw $xnum]
            echo [format "  %-10s (/64) = 0x%016x" $rname $val]
        } err]} {
            echo "  $rname = (error: $err)"
        }
    }

    echo "===== CSR Registers"
    foreach {rname csr_addr} $_RISCV_CSRS {
        set bits [expr {[lsearch -exact $_RISCV_CSR32 $rname] >= 0 ? 32 : 64}]
        if {[catch {
            set val [read_csr_raw $csr_addr $bits]
            set w [expr {$bits / 4}]
            echo [format "  %-10s (/%d) = 0x%0${w}x" $rname $bits $val]
        } err]} {
            echo "  $rname = (error: $err)"
        }
    }
}

proc force_halt_debug {{target_name ""}} {

}
