# G413 Carbon key matrix (from the discovery keymap)

7 rows x 22 columns, 104 keys, full-size ANSI. Diodes: driving a row pin low
pulls the column pin low, so current flows column -> row: QMK `COL2ROW`.
B1 and B2 read low at idle (B2 = BOOT1); they are not key lines.

Rows: r0=C4 r1=C5 r2=A5 r3=C0 r4=C10 r5=C11 r6=A10 (r6 = numpad only)

| col | pin | r0 C4 | r1 C5     | r2 A5 | r3 C0 | r4 C10 | r5 C11  | r6 A10 |
|-----|-----|-------|-----------|-------|-------|--------|---------|--------|
| 0   | C12 | Esc   | ` ~       | Tab   | Caps  | LShift | LCtrl   |        |
| 1   | D2  | F1    | 1         | Q     | A     |        | LGui    |        |
| 2   | B3  | F2    | 2         | W     | S     | Z      | LAlt    |        |
| 3   | B4  | F3    | 3         | E     | D     | X      |         |        |
| 4   | B5  | F4    | 4         | R     | F     | C      |         |        |
| 5   | C1  | F5    | 5         | T     | G     | V      |         |        |
| 6   | C2  | F6    | 6         | Y     | H     | B      |         |        |
| 7   | C3  | F7    | 7         | U     | J     | N      | Space   |        |
| 8   | A6  | F8    | 8         | I     | K     | M      | RAlt    |        |
| 9   | A2  |       | 9         | O     | L     | ,      |         |        |
| 10  | A0  | F9    | 0         | P     | ;     | .      | Fn      |        |
| 11  | A1  | F10   | -         | [     | '     | /      | Menu    |        |
| 12  | A3  | F11   | =         | ]     |       |        | RCtrl   |        |
| 13  | A4  | F12   | Backspace | \     | Enter | RShift | Left    |        |
| 14  | A7  | PrtSc | Insert    | Del   |       |        |         |        |
| 15  | C6  | ScrLk | Home      | End   |       |        |         |        |
| 16  | C7  | Pause | PgUp      | PgDn  |       |        |         |        |
| 17  | A9  |       | NumLk     | KP7   |       | KP1    | Right   | KP4    |
| 18  | C8  |       | KP /      | KP8   |       | KP2    | KP0     | KP5    |
| 19  | C9  |       | KP *      | KP9   |       | KP3    | KP .    | KP6    |
| 20  | A8  |       | KP -      |       |       |        | KP Ent  | KP +   |
| 21  | A15 |       |           |       |       | Up     | Down    |        |

All 104 keys verified on the keyboard (2026-12-12).
Empty cells at r3 c12 and r4 c1 are the ISO-only key positions.
