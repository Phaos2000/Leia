# 18 - .scl and .kbm reading and writing (include\Tuning.h)

Sources: A = Scala .scl format, https://www.huygens-fokker.org/scala/scl_format.html. B = Scala help, "Mappings" section, https://www.huygens-fokker.org/scala/help.htm#mappings. C = Surge tuning library reader, https://raw.githubusercontent.com/surge-synthesizer/tuning-library/main/include/TuningsImpl.h.

## 1. Verdict
Sound core (cents/ratio rule, nearest key, octave check, written files are valid), but two spec-valid kinds of input are refused for no good reason.

## 2. SERIOUS
S1. Tuning.h:192-256. Only text after a space or tab is ignored. A says "Anything after a valid pitch value should be ignored". C reads "100.0 cents" as 100 and cuts at "!". Leia refuses "701.955c", "5/4!x" or "3/2," ("not a number of cents" / "not a ratio"). Fix: read the longest valid number at the start of the token (sign, digits, one "." for cents; digits "/" digits for a ratio) and ignore the rest.

S2. leia_app_win.cpp:3344-3349 with Tuning.h:360. Any fault in a .kbm next to the .scl cancels loading a good .scl, but Leia uses only the .kbm's middle note, and only for a warning. B says mapping degrees "can be any number, also negative"; Leia refuses "-1". C also refuses "-1", so the two sources disagree on negative degrees, but both accept the .scl. Fix: when the .kbm does not read, still take the .scl and add "its .kbm was not read: <reason>" to the message. Accept negative whole numbers as degrees.

## 3. MINOR
M1. Tuning.h:178-201. A UTF-8 byte-order mark (BOM, Notepad's "UTF-8 with BOM") makes a first "!" line count as the description. The real description is then read as the note count, and the error points at the wrong line ("1/4-comma should be the number of notes"). A single carriage return as a line end (C accepts it) makes the whole file one line. Fix: strip EF BB BF at the start, and treat a lone CR as a line end.
M2. Tuning.h:85-101. A says archive files are ISO 8859-1 (Latin-1), but Leia stores the description bytes as if they were UTF-8. An accented name becomes invalid UTF-8 in tuningname= and on screen. Fix: if the line is not valid UTF-8, convert it from Latin-1.
M3. Tuning.h:233. A allows a count of 0 ("The lower limit is 0"). Leia refuses it. C refuses it too, so the sources disagree. Fix: read it as an empty table, or say "0 notes: 12 equal steps kept".
M4. Tuning.h:378. A table with nudges but no name (a tuningkeys= line without tuningname=) is written with the description "12 equal steps", which is false. Fix: fall back to the file name.
M5. Tuning.h:284-290. A negative cents value, or a note at 1200 or above that is not the last note, is refused rather than moved into the octave. When two notes are nearest the same key, the file is refused even if a free neighbouring key is less than 64 cents away. A and C set no ordering or range rule. Fix (optional): move notes into the octave by adding or subtracting 1200, and on a clash try the free neighbour key within 64 cents.

## 4. Checked and correct
- "!" lines are comments anywhere. Leading-space "!" lines also count as comments (more lenient than C, harmless).
- The description is the first other line and may be empty (A); the file name is used as a fallback.
- Count: whole number, spaces allowed (A), more than 12 refused with a plain message.
- "." means cents, "/" a ratio, a bare whole number means n/1 (A, C). Negative or zero ratios are refused (A). Ratios beyond 2^31-1 read (A).
- The last pitch must be within 1 cent of 1200. A file with fewer pitches than its count is refused, and extra lines after the count are ignored.
- Nearest key: at most 50 cents off, so always under the 64-cent limit. A note exactly halfway goes to the key in SCALE.
- The 64-cent check in parseTuningKeys (">= 64" refused) matches the rule.
- .kbm: 7 header values, "x" or "X", missing trailing entries are silent (B), map size 0 is linear (B), reference note on "x" is an error (B).
- Written .scl: comment, description, count 12, 11 cents values, then 1200 (valid by A). Written .kbm: 12, 0, 127, middle = reference = 60 + KEY, frequency in 12 equal steps from A = 440, octave degree 12, degrees 0-11 (valid by B).
- No setlocale anywhere in the code, so strtod and "%.3f" always use ".".

## Spec cases tests\test_tuning.cpp does not test
Text glued to a value; tab separators; "12 notes" on the count line; blank lines among the notes; "-3/2", "0/1", "0"; "+" signs; ".5"; the period written in cents in a hand-made file; period tolerance (1200.5 accepted, 1201.5 refused); extra lines after the count; notes out of order; a note at 1200 or above before the last line; 50 cents (halfway, key 0 taken); A's meanquar example file; BOM, CR-only, Latin-1, an empty file; a count with leading zeros; .kbm with negative degrees, degrees above the scale size, extra entries, "440" without a dot, a middle note that is not KEY; a bad .kbm blocking LOAD .SCL; sclText with a nudged table but no name.
