# Read the G413 Carbon matrix-discovery pair log from data EEPROM.
#   openocd -f interface/stlink.cfg -f target/stm32l1.cfg -f keyboards/logitech/g413_carbon/g413_carbon-matrix.tcl
# Read-only. "B3>C5" means: driving B3 low pulls C5 low (diode from C5 to B3).
# Add -c "set clear 1" before -f g413_carbon-matrix.tcl to wipe the log afterwards.

# Must match cand[] in keymaps/discovery/keymap.c
set names {A0 A1 A2 A3 A4 A5 A6 A7 A8 A9 A10 A15
           B0 B1 B2 B3 B4 B5 B6 B7 B8 B9 B10 B11 B12 B13 B14 B15
           C0 C1 C2 C3 C4 C5 C6 C7 C8 C9 C10 C11 C12 C13 C14 C15
           D2}

init
set base 0x08080640
if {[mrw $base] != 0x5852544D} {
    echo "No matrix log (magic=[format 0x%08x [mrw $base]])"
    exit
}
set n [mrw [expr {$base + 4}]]
echo "$n distinct pairs (in order first seen):"
set drivers {}
set senses {}
for {set k 0} {$k < $n} {incr k} {
    set a [expr {$base + 8 + 2 * $k}]
    set w [mrw [expr {$a & ~3}]]
    set e [expr {($a & 2) ? ($w >> 16) : ($w & 0xFFFF)}]
    set d [lindex $names [expr {$e & 0xFF}]]
    set s [lindex $names [expr {$e >> 8}]]
    echo [format "%3d  %s>%s" [expr {$k + 1}] $d $s]
    if {[lsearch $drivers $d] < 0} { lappend drivers $d }
    if {[lsearch $senses $s] < 0} { lappend senses $s }
}
echo "driven pins ([llength $drivers]): [lsort -dictionary $drivers]"
echo "sensed pins ([llength $senses]): [lsort -dictionary $senses]"

if {[info exists clear] && $clear} {
    halt
    # FLASH_PEKEYR unlocks data EEPROM writes; PECR.PELOCK relocks them.
    mww 0x40023C0C 0x89ABCDEF
    mww 0x40023C0C 0x02030405
    mww $base 0
    mww 0x40023C04 [expr {[mrw 0x40023C04] | 1}]
    resume
    echo "log cleared"
}
exit
