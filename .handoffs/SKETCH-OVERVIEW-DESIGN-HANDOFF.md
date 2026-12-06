# Leia - full sketch overview: design handoff

Status: future feature / planning only. Do not include in current release. Preserve accepted release and optimization changes.

## Goal
Make arranging a long sketch practical beyond the existing eight visible cells. It stores up to 9999 chord entries without timing. Preserve the eight-cell performance view and existing SKETCH key mapping.

## Proposed direction
Add a dedicated Sketch overview/editor reachable directly from sketch controls, preferably in both editions. Explore a scrollable grid of rows of eight, with ordinal numbers, chord names and current page/selection. Avoid a time grid: entries have no duration or timing. Fit the editor size without sacrificing readability.

## Workflow to design
- Open overview, scroll or jump to a chord number/page, select a chord, audition it, move or drag it across rows/pages, and return to normal view.
- Consider range selection and block moves, copy/delete, undo/redo, insertion indicators and edge autoscroll. Design keyboard navigation and accessible focus.
- Keep performance page and visible eight-key mapping predictable; define selection, page alignment, playback pointer and FITS NEXT behavior after edits.
- Prefer a virtualized grid: render only visible rows, avoid copying all entries per repaint or per drag. No additional realtime audio-thread work.

## Investigation and acceptance
Read shared sketch model, reorder/undo and serialization paths, standalone and plugin editors, Help, and optimization handoffs. Establish existing invariants before coding. Test empty/1/8/9/large/9999 entries, drag across distant rows, undo/redo, persisted exact pitches/order, resize, keyboard accessibility and CPU/memory. Do not silently change stored format or musical behavior. Prepare a proposal and mockup for review before implementation.
