# Mono Super

Six tracks of the Elektron Monomachine in one native **CLAP and VST3**
instrument for Windows, macOS and Linux. Each track has a choice of 22
machines, EQ, filter with key tracking and its envelope, distortion, AMP
envelope, sample rate reduction, tempo-synced delay, level and three LFOs.
Sequence up to 64 steps in each of 128 patterns. Mix to stereo or route the
three stereo pairs separately.

**[Download Mono Super 1.0.2](https://github.com/nerazin/mono-super/releases/tag/v1.0.2)** ·
[What's new](#whats-new-in-102) · [Installation](#installation) · [Controls](#controls) ·
[Accuracy and limits](#accuracy) · [Build from source](#build)

![Mono Super with six track level sliders above the stereo meters and three LFO destinations](docs/screenshot.png)

## What's new in 1.0.2

- **System file dialogs.** Choose **Import SysEx…** from KIT or the
  top-left menu. Windows opens the system file dialog and Linux uses
  your desktop's file chooser. The same applies to exports and to loading
  or exporting a DigiPRO waveform. macOS keeps its Finder panels. The
  128-slot kit grid and the import and export reviews stay inside Super.
- **New FX tracks.** When you change a synth to an effect without a
  previous input assignment, it starts on **INP A+B**. This also applies
  when pasting a machine or track. Connect a stereo
  source in the DAW. Switching between effects keeps your chosen input.
- **Editing and undo.** A continuous VST3 knob drag sends one start and
  one end to the host. Fast successive drags stay separate, even when
  the host delays its UI timer. Adjusting locks on several steps gives
  the host one change when you let go. Repeating an unchanged lock
  value leaves the history alone.

Native Windows testing in Ableton Live and Reason is still pending.
See [what was tested](#accuracy), the [1.0.2 release notes](docs/releases/1.0.2.md)
and [changes in 1.0.1](docs/releases/1.0.1.md).

## Installation

Choose one ZIP from the [release page](https://github.com/nerazin/mono-super/releases/tag/v1.0.2).
**Keep the format used by your existing projects** when upgrading.
If you're starting a new project, use either format supported by your host.

Quit the DAW, extract the ZIP and copy the **whole** `Mono Super.clap` or
`Mono Super.vst3` item into the matching folder. Create the folder if needed.
Leave the Contents directory inside the bundle. Restart your DAW, rescan if
needed, add Mono Super as an instrument and play a note on MIDI channel 1.

| System | CLAP folder | VST3 folder |
|---|---|---|
| Windows x64 | `C:\Program Files\Common Files\CLAP` | `C:\Program Files\Common Files\VST3` |
| macOS 11+, Apple silicon and Intel | `~/Library/Audio/Plug-Ins/CLAP` | `~/Library/Audio/Plug-Ins/VST3` |
| Linux x86_64 | `~/.clap` | `~/.vst3` |

- **Windows 10** (version 1607 or later) **and Windows 11** binaries are
  unsigned. **macOS** bundles are ad hoc signed
  without Developer ID or notarization. The OS may block downloaded plug-ins.
  You can also [build locally](#build).
- **Linux** downloads need glibc 2.35 or later, X11 or XWayland, Xlib,
  Cairo, libsystemd and a sans-serif font. On Debian 12+ or Ubuntu 22.04+
  install `libx11-6 libcairo2 libsystemd0 fonts-dejavu-core`. For file
  dialogs, use a desktop session with `xdg-desktop-portal` and a file
  chooser backend such as `xdg-desktop-portal-gtk` or `xdg-desktop-portal-kde`.
- Each download includes [installation notes](INSTALL.txt) and licenses.
  Compare your ZIP's SHA-256 with `SHA256SUMS` on the release page.

**Start with the monitoring level low.** A tempo drop with a long delay can
produce sustained loud noise, even with feedback at zero. Extended Ranges
also allows feedback above unity. See [the limits](#verification-limits).

### Display scaling

Leave Windows at your usual display scale. At **125%** the editor draws
at **1710 × 690 pixels** with its own zoom at 100%. On a 1366-pixel laptop,
click the display button to the left of the machine name and choose **75%**
for a **1283 × 518** view in a DPI-aware host. Reopen the menu and choose
**Set 75% as Default Size** to use that zoom in new instances.

On Windows and Linux the plug-in takes its scale from the host and keeps
zoom separate in the project. On Windows it can also follow the monitor
directly. If Windows gives the DAW a lower-resolution window, Super uses
DirectComposition to draw at the physical resolution. If that path is
unavailable, the editor falls back to drawing at the window's resolution.
A DAW or remote desktop that stretches the final image can still soften it.
On macOS, AppKit handles Retina scaling.

Drag a side to set the width or the top or
bottom to set the height. The other dimension follows the panel's aspect
ratio when the host asks Super to constrain the size. Small Windows
readouts use brighter text and align to the physical pixel grid.

## Choosing a format

Both formats use the same fixed-point engine, 1,596 parameter IDs and
project data. DAWs identify them as separate instruments. A project saved
with one format usually needs that format to reopen. For moving kits,
patterns or user waves, see [SysEx files](#the-kit-memory-patterns-and-sysex).

- **CLAP** keeps the original plug-in ID and Bitwig remote pages. Use it
  for host parameter modulation, CLAP undo and transport changes within
  an audio buffer. Each of those features depends on host support.
- **VST3** groups automation by range, track and page in hosts that show
  parameter groups. It processes notes and automation at their sample offsets. It reads
  tempo, position and loop state at the start of each host buffer. Standard
  MIDI mapping adds 54 hidden parameters for pitch bend, CC1 and CC2 on all
  16 channels and CC3 on the first six. Enable the auxiliary output buses
  in your host for C/D and E/F. Host support for MIDI SysEx varies.
- **Windows and Linux** use the system Open and Save dialogs for SysEx
  files. Choose a local file, including a bank with several dumps, or
  cancel to leave the project alone. The plug-in remembers the last
  folder for this instance. Exports use the `.syx` extension.
  DigiPRO Manager supports LOAD and MOVE. Drag and drop there is
  specific to macOS. Keyboard focus and
  shortcut forwarding depend on the host. On Linux the VST3 editor needs
  the host's `IRunLoop` interface. If the host only provides it through
  the editor frame, incoming SysEx and parameter list updates may wait
  until the editor is opened or the host requests project state.
- **macOS** keeps the AppKit editor and system file panels. The two
  formats can be open at the same time.

### Undo and redo

Use the DAW's Undo and Redo commands. For a knob, hold the button,
drag and release. A single Undo should return to the value before the
drag. Redo should restore the end value. The DAW owns the history and
decides how to group edits and record automation.

For changes outside the automation parameters, including step locks,
machine assignments and SysEx imports, a CLAP host with the undo
extension can save the whole edit as a snapshot. In VST3 Super flags
the project as changed. Whether the DAW records those changes in its
undo history depends on the host.

## Sound engine

The DSP is a fixed-point C port of Monomachine OS 1.32B, written from its
DSP56300 kernels and machines. The LFOs, knob smoothing and sequencer are a
port of its main-CPU code. Both were checked against that code running in
emulators. No firmware code is in this repository. Its tables are generated
from formulas at start-up, except these, which are data no formula makes and
are copied from the unit (the same as in Mono Extra):

- the oscillators' band-limited impulse (515 words, used by SWAVE and
  RINGMOD), as in Mono Track, Mono SWAVE and Mono Ringmod;
- SID's combined waveform, the one its WAVE calls MIX (4096 bytes,
  `source/cores/mono_sid_mix.h`);
- DPRO WAVE's waveform memory and BBOX's 24 drum samples (71,520 words,
  `source/cores/mono_dpro_rom.h`);
- the factory Digibank, the 64 waveforms DDRW and DENS play (131,072 words,
  `source/cores/mono_dpro_bank.h`);
- the interpolator DDRW and DENS read their waves through (81 words of its
  kernel and five that say how its steps were rounded: `dp_kern`, `dp_step`
  in `source/cores/mono_dpro.h`).

The code began as [Mono Track](https://github.com/nerazin/mono-track-clap)
0.25.0, where each track is a plug-in of its own and the six-track one is
called Mono Track SUPER. Mono Super goes on from there towards the whole
instrument; Mono Track keeps its SUPER as it is. Mono Track's README describes the original editor, patterns and
data pages. See [Precise values](#precise-values) for the readouts added here.

## Upgrading

**Upgrading from 1.0.0 or 1.0.1.** Save a copy of your project and replace the
plug-in with the same format. Both formats keep their instrument IDs,
1,596 automation IDs, project format and reported latency. The optional
Windows diagnostic instrument **Mono Super Test** has separate IDs.
Public downloads contain **Mono Super** with diagnostic logging disabled.

**Upgrading from 0.34.1 to 1.0.0.** Keep using CLAP for earlier projects.
The project format, automation IDs, sound engine and reported latency at
44.1, 48 and 96 kHz are unchanged. During an inactive project restore the
plug-in now requests a full rescan when machine-specific defaults change.

**Upgrading from before 0.34.1.** Selecting a machine now loads only its SYN
defaults. Choose **RESET TRACK** for the previous full reset. The display
button with **⌥** to the left of the machine name opens the main menu.
ON/OFF dials have two stops. Press `/` to toggle keyboard capture and
[use your DAW keyboard to set the next trig’s pitch](#keyboard-capture).
Projects, automation IDs and latency are unchanged.

**Upgrading from before 0.34.0.** Open **KIT → Import SysEx…** to choose individual
items and their destinations. In **PATTERN**, use the kit button below the
grid to set or remove a link. File exports warn about changes to the sound
or sequence before writing. The [file and kit guide](#the-kit-memory-patterns-and-sysex)
includes an example. The project format, automation IDs and latency are unchanged.

**Upgrading from before 0.33.0.** Open **KIT → DigiPRO Manager…** to audition all 64
slots and edit individual user waves. Existing projects keep their bank,
automation IDs and latency. Moving a wave can change the sound of any kit
or lock using its slot. See [DigiPRO Manager](#digipro-manager).

**Upgrading from before 0.32.3.** A host reset now clears the pitch that track 1 could
inherit from track 6 on a previous run. A MIDI clock or transport message
between two quick POLY edits can no longer cut off a held note. The project
format, automation IDs and reported latency are unchanged.

**Upgrading from before 0.32.2.** Pattern changes can sound different on the first step and
on notes held across a kit change. Each synth track takes its new sound on its
next note or AMP trig. Save your kit edits before selecting a pattern linked to
a different kit. The project format, automation IDs and reported latency are
unchanged from 0.32.1. See [the checks and limits](#accuracy).

**Upgrading from before 0.32.0.** Old projects open with their saved settings. Attacks, LFO slides,
input effects and machine changes can sound different. The plug-in also reports a longer
[latency](#how-it-behaves). See [Accuracy](#accuracy) for the measurements and limits.

## Controls

- **Main menu.** Click the **⌥** display or its dropdown arrow to the left of
  the machine selector. Both open the size presets, default size, precise values,
  Extended Ranges, file and kit commands. Hover over the button to see the
  current zoom. The version above it is just a label.
- **ON/OFF dials.** Drag up or scroll up for ON, down for OFF. Double-click
  the dial to reset it, or double-click the value to type `ON` or `OFF`.
  This applies to GND NOIS **STON**, SWAVE PULS and SID **PWRS**, VO-6
  **V-SW** and DPRO WAVE **WPRS**. Edits and new locks use 0 or 127.
  Existing locks, kit values and host automation keep their original numbers.
  Values below 64 read OFF and values from 64 up read ON.
- **Tracks 1-3 and 4-6 are two groups**, as the unit has two DSPs of three tracks.
- **MACHINE** (per track): GND SIN, GND NOIS, SWAVE SAW, SWAVE PULS, SWAVE ENS, FM+ STAT, FM+ PAR, FM+ DYN, VO-6,
  SID 6581, DPRO WAVE, DPRO BBOX, DPRO DDRW, DPRO DENS, GND GND (since 0.15.0, below), and
  the FX machines THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER and FLANGER. Click the machine name at the top
  left to open the list. Use Up and Down to highlight a machine. Esc or a click outside closes the list.
  - **Click a name or press Enter** to load the machine's eight SYN defaults,
    including hidden knobs. AMP, FILT, EFX and all three LFOs keep their settings
    and sounding locks.
  - **Click RESET TRACK or press Shift+Enter** to load the machine and reset
    SYN, AMP, FILT, EFX and all three LFOs. For an effect, AMP DEC and REL
    both reset to 64. Return works like Enter. You can also press the selector
    and drag to either the name or RESET TRACK before releasing.
  - Both actions work on the current machine too. They leave LEVEL, KIT ASSIGN and the patterns intact,
    including stored step locks. Only sounding locks on the reset pages are cleared.
    A newly assigned effect defaults to **INP A+B** and its INP knob starts
    at 64. Switching from one effect to another keeps the input, including
    NEIBOR or a bus. Leaving FX clears the assignment. Loading a project
    or a kit keeps the routing it saved.
  - Each edit in this list is one state change in hosts with CLAP undo. Undo restores the previous machine
    and settings together. To automate machine changes, use the host's **MACHINE** parameter directly.
    A new value there resets all seven pages using Super's host defaults. Repeating the same value does nothing.
- **OUT AB, OUT CD, OUT EF** (per track): the buses the track is added to. They are the plug-in's three stereo
  outputs, A/B the main one. Every sum goes through the unit's 24-bit limiter.
- **INPUT** (per track, read by an FX machine):
  - **NEIBOR** takes the previous track's audio. Tracks 1 and 4 both hear track 3
    two blocks later (32 samples at 44.1 kHz). Track 6 sends pitch to track 1 for
    SID and WAVE, but its audio is unavailable on NEIBOR.
  - **INP A, INP B, INP A+B** take the plug-in's audio input. The six tracks read
    it at [different positions](#how-it-behaves).
  - **BUS AB, BUS CD, BUS EF**: that bus as it stands when the track runs. On tracks 1-3 that is the earlier tracks
    of the group; on 4-6 it is all of tracks 1-3 and the earlier ones of 4-6. A track that also goes out to the
    bus it reads replaces it: an insert.
- **ROUTING**: NORMAL; AB=MIX, all three buses summed on A/B; 6xMONO, track n alone on output n, A to F.
- **Notes** reach the track of their MIDI channel, 1 to 6. A note-on from outside ends the notes the track's own
  sequencer still holds, as on the unit. A track keeps the keys held in the order pressed, as the unit does: the
  newest sounds, and when it is let go the one under it sounds on, at its pitch, **with no new trig**.
- **PORTAMENTO** (per track; the unit's KIT > TRIG): **ALWAYS**, every note glides by the AMP page's PORT;
  **ONLY LEGATO**, a note played alone does not glide and a note played over a held one does. The unit does this
  by sending PORT as 0 from a note played alone until its next knob slew (up to 5.8 ms later).
  PORT returns a quarter of the remaining distance each time, reaching nine tenths after
  about 46 ms. A second note played sooner glides faster than the knob says.
- **LEGATO AMP, LEGATO FILT, LEGATO LFO** (per track, ON unless set; the unit's LEGATO TRIG MODES): whether a note
  played over a held one trigs the AMP envelope, the filter envelope and the LFOs. A note played alone trigs all
  three. They act on notes from outside and on the sequencer's alike (a sequencer's note over a key held from
  outside is such a note).
  In **POLY**, each voice keeps the PORTAMENTO mode and three LEGATO switches
  of the track it occupies. The source supplies the sound, including AMP PORT
  and LEVEL. Stealing a voice releases its old note before the new attack.
- **TRIG POS** (per track: OFF, 1 to 6): the track's notes, from outside and from its sequencer, also play the
  track named, and on along the chain if that track has a TRIG POS too. A track that names itself names none.
- **MULTI TRIG CH** (OFF, 1 to 16; 7 unless set, as the unit): notes on it play several tracks at once, by
  **MULTI MODE**:
  - **ALL TRK** plays all six and starts **MULTI ENV**. One envelope controls tracks 1–3
    and one controls 4–6. They use the ATK, DEC, SUS and REL of tracks 1 and 4 respectively.
    Both stay open until the first MULTI TRIG note. Each new note starts the attack and
    releasing the last note starts the release. REL 127 holds. Other channels leave them alone.
  - **SPLIT KEY**: keys below **SPLIT KEY** play the tracks before **SPLIT TRACK**, the others that track and
    those after it. MULTI ENV does not move.
- **PATTERN BANK, PATTERN NUMBER, PATTERN CHANGE**: the pattern all six tracks play, A01 to H16: the unit has one
  pattern for its six tracks, with one length, one speed and one playhead. A change waits for the pattern's end;
  with CHANGE at NOW it happens at once. BANK and NUMBER can be modulated.
  - Each track's own `n PATTERN BANK`, `n PATTERN NUMBER` and `n PATTERN CHANGE` are then the same three by
    another name: moving one, in the host or in a track's editor (its pattern grid), moves SUPER's and the other
    tracks'.
  - A pattern's length and speed (the editor's SCALE row) are the same on all six: changing them on one track
    changes them on the others. Until one is changed they are track 1's.
- **Host transport.** A seek or loop turn takes a queued pattern at the new
  position. Stop ends the sequencer's notes, pending swing hits, step arpeggios,
  slides and locks. Keys you play can stay down through a stop or seek. A
  keyboard arpeggio can keep playing at the host tempo with transport stopped.
  When a step and a keyboard chord share an arpeggiator through TRIG POS,
  stopping removes the step notes. A keyboard chord latched by SID stays latched.
  Super reads CLAP transport events at their sample positions, including tempo
  ramps and loop boundaries inside a buffer. For external sync, let the host
  follow the clock. Super ignores raw MIDI Clock, Start, Continue, Stop and
  Song Position messages. They cannot start a second clock or apply pending
  changes early. SysEx file and event handling is unchanged.
- **PATTERNS**: **ALL TRACKS**, as above; **PER TRACK**, each track plays the pattern its own parameters name, with
  its own length and speed, and SUPER's three do nothing. A project saved by 0.5.0 or earlier opens at PER TRACK,
  as it played.
- **TRANSPOSE** (the unit's TRANSPOSE window). These are settings of the pattern, as on the unit: the parameters
  show those of the pattern playing and change with it, and moving one changes that pattern.
  - **PATTERN TRANSPOSE** (-64 to +63 semitones): moves the notes of every track.
  - **n TRANSPOSE**: moves track n's notes.
  - **n SCALE**: `---`, the sum of both; **FIX**, only the track's own (for a track of drums, which a transposed
    pattern should leave alone); **MAJ** and **MIN**, the sum, and a note that then lies off the major or minor
    scale of **n KEY** plays a semitone lower.
  - They move the notes a track plays, from the sequencer and from outside alike, and a step's pitch that comes
    with no trig; a note moved out of the MIDI range is not played. TRIG POS passes a note on as it came, and each track it reaches transposes it its own way.
  - A change waits until the track has no key held, so a held note is let go as the note it began as.
- **SWING** (50% to 80%; the pattern's, as TRANSPOSE's settings are): the steps in a track's swing track run
  later by that much of the way to the next step: at 80%, 0.6 of a step. Fresh patterns start with swing on
  every second step through step 32. Pages 3 and 4 take their swing from pages 1 and 2 when you extend the pattern.
  In Normal with ALL TRACKS, each hit schedules the next one. If you queue a
  faster pattern before the last hit, the new first step's swing still uses the
  old step duration. At 1× going to 2×, a first step swung to 75% can fall on
  step 2. You hear step 2 twice if its own timer is already due. Queuing after
  the last hit leaves the first timer as scheduled. Super keeps fractional
  timing between MIDI clocks. At 125 BPM, 1× and 66% swing, the offbeat is
  38.4 ms late. A Monomachine following external MIDI clock rounds that to
  two pulses, or 40 ms. See [Accuracy](#accuracy).
- **Slide** (the unit's slide track): a parameter locked on a step of a track's slide track moves from there to
  the value it is next locked to, a step each MIDI clock, and arrives when that step does. What moves is the knob's
  target, which the sound follows as it follows a knob. Use **SLIDE SWING** under LANES to edit both tracks
  above the pads. Their steps are saved with the pattern.
- **The arpeggiators**, one a track, their settings the pattern's (the parameters show the pattern playing's):
  - **n ARP MODE**: OFF; **KEY**, the keys held, a key let go leaves the cycle, the last one stops it; **SID**, a
    chord goes on playing after its keys are let go, until a new key (one key alone does not arpeggiate); **ADD**,
    keys add to the cycle until all are let go.
  - **n ARP SPD** (1 to 96): MIDI clocks a step; 6 is a 16th.
  - **n ARP PLAY**: TRUE (the order played), UP, DOWN, CYCLE (up and down), RND.
  - **n ARP RNGE** (1 to 9 octaves) and **n ARP OJMP** (how many steps before the chord's end the octave moves on).
  - **n ARP TRIG AMP, FILT, LFO**: whether each note trigs them. With all three on a note is a note-off and a
    note-on; with one off the pitch moves and the trigs that are on are set. A cycle's first note trigs all.
  - **n ARP LEN** sets the length of the rhythm and offset track, 1 to 16 steps in Normal and up to 64 in
    [Extended Ranges](#extended-ranges-experimental). Edit the rests and semitone offsets in **ARP**.
    They are stored with the pattern.
  - At a queued change the outgoing arpeggiator gets its last clock.
    OFF takes effect immediately. With KEY, SID or ADD the new cycle starts
    on the first new note, including one on step 1. Receiving a dump for
    another slot leaves the current cycle and the queue alone.
  - The sequencer's notes go into the arpeggiator as keys do. Its notes are transposed as any (TRANSPOSE).
  - Its clock is the host's while that plays, and runs on at the host's tempo while it is stopped, as the unit's
    does.
- **The joystick** (the unit's KIT > ASSIGN, tabs JOY R/L and JOY U/D). From MIDI the stick is the pitch bend
  (right and left), controller 1, the mod wheel (up), and controller 2, breath (down). Each of the four
  directions has two rows, **n JOY R 1 PAGE, DEST, ADD** and so on: the page and the parameter it moves (DEST 1 to 8,
  the knob's place on the page; on PTCH the range, as BEND) and by how much at the stick's end.
  - **n JOY MIRR R/L, U/D**: on, the second direction of the pair (left, down) takes the first one's rows with ADD
    the other way; off, it has its own.
  - As a new kit has them: right and left bend the pitch a whole tone each way (MIRR on); up closes the filter's
    WDTH, down raises its BASE.
  - A track's **BEND** is JOY R's first DEST by another name.
  - On an individual channel the stick moves that track. AUTO TRACK follows
    EDIT TRACK. MULTI TRIG reaches all six, even in SPLIT KEY. In POLY, the
    source track, AUTO TRACK and MULTI TRIG move all voices. The other
    individual channels have no effect on the stick.
- **MUTE** (per track): the unit's mute. MIDI controller 3 on a track's channel sets it, as on the unit (0 opens
  the track, any other value mutes it). A muted track's sequencer plays no step and sets no lock, and MULTI TRIG
  passes it by. Muting ends the notes its sequencer holds; if it holds none, the AMP envelope is released, a key
  held from outside too. Notes on the track's own channel still play it. TRIG POS does not pass the sequencer's
  notes on to a muted track. The playhead keeps moving, existing locks stay
  active and slides already in motion continue. Unmuting waits for the next hit.
- **POLY** gives the selected track six voices, starting with voice 6. Turning
  it on releases the previous notes. With ALL TRACKS, all six playheads
  keep time while only the selected sequencer plays new steps and locks.
  - Changing the selected track keeps held pitches on the voices that played
    them. A voice takes its new sound on its next note. The transpose stays
    until a transpose edit, pattern change or mode switch.
  - Turning POLY off ends sequencer notes. Held input notes continue on their
    physical tracks until you release them. The original MIDI channel can
    still release a key after a change of source.
- **AUTO TRACK CH** (OFF, 1 to 16): the unit's auto track channel. Notes on it play the track shown (the bright cell
  of the band); a note's release goes to the track that got the note. It is 1 unless set, where the unit has 9, because
  a host sends channel 1 unless told otherwise. With it at 1, track 1 is played by channel only while it is the one
  shown; set it to 9 or OFF to play track 1 on channel 1 at all times, as on the unit. (The unit asks for a track's
  own channel first, so there the two never meet.)
- **TRIGS / SLIDE SWING**, in the editor, under LANES: what the lanes over the pads are. At TRIGS they are the
  AMP, FILT and LFO trigs, as in Mono Track. At SLIDE SWING the first is the track's **slide track** and the second
  its **swing track**. On every lane, as in FL Studio's step sequencer (since 0.22.0): a click switches a cell, and a
  drag gives every cell it crosses on that lane the state the click gave it; a right-click clears a cell and a right
  drag clears every cell it crosses. A drag stays on the lane it started on, and a press, with its drag, is one undo
  step. Ctrl-click is a left click here. **SWING** beside them is the pattern's swing amount.
- **Link a pattern to a kit.** Open **PATTERN**. Hover over a cell to see its
  kit number and name. A dot marks a link. Amber means the kit is missing.
  Right-click, Ctrl-click or use the arrow keys to move the blue frame without
  playing the pattern. Click the **KIT** button below the grid. It always
  names the framed pattern.
  - Choose a stored kit to recall the next time you select that pattern.
    Changing a link leaves the current sound and unsaved edits alone.
  - **SAVE PLAYING + LINK** stores the working sound at the chosen
    number and links the pattern in one undo step. Saving over a kit affects
    every pattern that uses it.
  - **KEEP CURRENT / UNLINK** removes the link. Kits and links are shared
    by both ranges. In PER TRACK, track 1 selects the kit for all six tracks.
    For a pattern without trigs, use **NOW** to recall the saved link.
- **The pattern grid's CPY and PST** take the whole pattern at PATTERNS = ALL TRACKS: all six tracks' steps and
  locks, their swing and slide tracks and arpeggiators, TRANSPOSE's settings, the swing amount and the pattern's
  kit, as the unit's PATTERN COPY does. At PER TRACK they take the track shown's alone, as in Mono Track.
  **CLR** beside them (since 0.23.0) is the unit's CLEAR PATTERN for the pattern under the frame: at ALL TRACKS all six
  tracks and the pattern's own settings, as a cleared pattern of the unit's, its kit kept; at PER TRACK the track shown's
  part alone.

The host lists separate **Normal** and **Extended** groups. For example,
`3 AMP ATK` belongs to `Normal/TRACK 3/AMP` and `3 Extended AMP ATK` to
`Extended/TRACK 3/AMP`. Each mode has 798 parameter IDs, including hidden ones.

### The editor (since 0.16.0)

Everything above is on the editor; nothing is left to the host's parameter list alone. The window shows one track's
pages, as before, and under the pads **the six tracks' band**:

- **A track's cell**: its number, its machine's icon and name. A click on it brings that track's editor (the EDIT
  TRACK parameter); the cell of the track shown has a bright frame. **A right-click** opens the unit's SUPER COPY for
  that track (since 0.23.0), in the pattern playing, which is the one shown. Ctrl-click still brings the track's
  editor.
  - **Copy Track / Paste Track / Clear Track**: its steps with their notes, locks, slide and swing tracks, the
    track's TRANSPOSE and its arpeggiator with its rhythm track, and its machine with its pages, KIT ASSIGN's rows
    and KIT > TRIG's settings. A clear takes the steps and leaves the machine.
  - **Copy Melody / Paste Melody / Clear Locks**: a paste clears the track's locks first, then takes the trigs and
    notes alone. Clear Locks is the unit's CLEAR LOCKS: the locks, the slide and swing tracks, the transpose and the
    arpeggiator; the trigs and notes stay.
  - **Copy Machine / Paste Machine / Clear Machine**: the machine, its pages, KIT ASSIGN's rows and KIT > TRIG's
    settings; a clear is GND SIN at a new kit's values. The steps stay.
  - A paste names the track it was copied from; each paste and clear is one undo step. The unit's own UNDO (the
    same key again) is the host's undo here. Outputs, input and LEVEL are not copied (as in Mono Extra).
  - **MUTE**, amber while the track's sequencer is muted.
  - **OUT AB, CD, EF**: the buses the track is on.
  - **ARP**: bright while the track's arpeggiator is on; a click opens that track's ARP window.
  - **IN**: an FX machine's input, a list (NEIBOR, INP A, INP B, INP A+B, BUS AB, CD, EF). A machine that makes its
    own sound has none.
  - **LV** controls the same final output level as **TRK LV** in the upper right. Mix all six tracks
    without changing the track you're editing, even with a setup window open. The AMP VOL knob and
    its locks stay where you left them. In POLY, the selected track's level applies to all six voices.
    - Drag left or right, or scroll. Hold **Shift** for fine adjustment.
    - Double-click the slider to reset to 127. Double-click the number to type a level or a value in dB,
      such as `-12 dB`.
    - The white handle shows the stored level. Violet shows host modulation. The number shows the
      resulting level and switches to the value you're setting while you drag.
  - **The meter**: the track's level after LEVEL, left over right, over 54 dB; amber from 6 dB under full scale,
    red at it.
- **The unit's own cell**, right of them: **ROUTING**, **PATTERNS** (ALL TRACKS / PER TRACK), **POLY** and **AUTO
  CH**.

**POLY in the track band.** Turn on **POLY** at the right. The track with the white frame supplies the sound
for all six voices. Its number and machine appear at the left of the shared row. **MUTE** controls its
sequencer and **ARP** opens its arpeggiator. **OUT**, **IN** (FX only) and **LV** apply to all six voices.
The precise dB value appears beside LV. Double-click either readout to type a level, or the slider to reset.

Each voice shows its held note after TRANSPOSE in blue. The first note goes to voice 6. **HELD** counts
the occupied voices, up to six. When the note ends, the name clears and the stereo meter continues to
show the release. A dim header still shows the machine stored on that track. Click the header to make it
the source. Turn POLY off to see each track's own controls again. The shared row uses the selected
track's existing automation lanes and leaves the other tracks' settings in place.

Windows open over the LFO page, as VEL's and KEY's do, and close by their cross, by Esc or by a click outside:

- **JOY** (under ASSIGN, beside VEL and KEY): the stick's four ways, each with two rows of PAGE, DEST and ADD, and
  MIRR R/L and MIRR U/D in the window's bar. With MIRR on, JOY L takes JOY R's rows (JOY D takes JOY U's) and its
  own are still. A DEST reads as the parameter it is.
- **ARP** shows MODE, PLAY, SPD, RNGE, OJMP, LEN and the three trig switches for the selected track.
  The **rhythm and offset track** shows 16 steps at a time. Steps past LEN are dim.
  - The blue column and **STEP** counter follow the arpeggiator, including rests. A rest has a hollow
    square. In Extended Ranges the blue dot marks the page playing. The white tab stays on the page
    you chose. Hover over a step to see its number and offset or REST.
  - Click a square below the graph to switch a step off or bring it back at zero.
    Click in the graph to set an offset, drag across steps to draw, or double-click to reset to zero.
    A quick drag fills in the steps it crosses. The graph marks two octaves each way.
    Drag past the edge to reach −64 or +63 semitones.
  - Scroll over a step to move by one semitone per wheel notch. A trackpad takes eight points of travel
    per semitone and ignores momentum after lift-off. Scrolling leaves rests alone.
  - Double-click the number below a square to type a whole number from −64 to +63, such as `+7` or
    `-12 st`. Return or Tab applies it. Esc cancels. Entering a value on a rest turns that step on.
  - Each drag or continuous scroll is one undo step. Offsets and rests belong to the pattern and
    have no automation lanes.
- **TRANSPOSE**: each track's transpose, SCALE and KEY, and the pattern's.
- **TRIG**: the six tracks' TRIG POS, PORTAMENTO and the three LEGATO switches (the unit's KIT > TRIG).
- **MULTI TRIG**: MULTI ENV's ATK, DEC, SUS and REL, the split's key and track, the channel and the mode.
  When a kit has different envelopes, **MULTI ENV · 1–3** shows the first group's
  settings on the dials. The **4–6** row below highlights the values that differ.
  Moving a dial, typing a new value or changing it through automation sets that
  field across all six tracks. For example, changing ATK leaves separate releases intact.

JOY and ARP stay open when you select another track and show its settings.
Click a list to open it or a switch to toggle it. Drag a dial or a numeric box
up and down, or scroll over it, to change the value. Hold **Shift** for fine
adjustments. All setup dials take the same movement to cover their range. In particular,
PAGE, DEST and ADD respond the same way in JOY, VEL and KEY.

**Type a setup value.** Double-click either line below a dial in JOY,
ARP, TRANSPOSE or MULTI TRIG, or double-click the SWING or track TRANSPOSE number.
Type the displayed value or a compatible unit. Examples include `C#4` for SPLIT KEY,
`-24.1 dB` for MULTI ENV SUS, `1/8T` for ARP SPD, `-1 oct` for TRANSPOSE and
`67%` for SWING. For JOY, type a page such as `AMP` and a destination on that
page such as `VOL`. DEST also accepts a position from 1 to 8.

- **Return** or **Tab** accepts the edit. Invalid text stays selected so you can correct it.
  **Esc** cancels. Clicking elsewhere accepts valid text and discards invalid text.
- **Double-click the dial** to reset it. For SWING and track TRANSPOSE, the
  number highlights when you point at it. Double-click the number to type or
  double-click the empty space on either side to reset.
- Each change sends one gesture to the host for undo and automation in the active range.
  These setup controls take no step locks or host modulation.

#### Keyboard capture

Tap **`/`** while Super’s window has focus, or click anywhere on the
**KEYBOARD CAPTURE** button, including the outlined **`/`** keycap.
A gray **ON** means capture is enabled but the keys are going elsewhere.
**DEFAULT** sets how capture starts. The shortcut leaves text fields
and modified keys alone.

**1.0.1 on Windows and macOS.** Click in the editor first. The thin
light outline shows that the editor has focus. It stays lit when you
turn keyboard capture off. On Windows, Super keeps the same window
and focus when you change tracks or machines in Super.

With capture on, use **1–8** and **Q–I** for trigs and **A**, **S** and
**D** for REC, ERASE and clearing locks. Other unmodified typing keys,
including **J K L** and **Z X C V B N M**, stay silent. Tap **`/`**
to give those rows back to the DAW. Tap it again to resume capture.
Holding **`/`** changes capture only once. Space still goes to the host
unless you are holding a trig key.

On Windows the editor also accepts keys forwarded by the VST3 host.
Super can handle only events delivered to its window or plug-in view.
If the DAW takes a key first, try turning off its computer MIDI keyboard
and click in Super again.

**Windows scrolling in 1.0.1.** A quick run of wheel notches speeds up
an edit. Hold **Shift** for fine adjustment. Fractional touchpad motion
accumulates without acceleration. Small reversals as you lift your fingers
are filtered. Step pitches still move one semitone per notch.

To enter C♯ with your DAW’s computer keyboard, press **`/`**, play and
release C♯, then press **`/`** again and tap a trig key. Super remembers the
last incoming note for the track on screen while capture is off, even if the
DAW sends it on a different channel or an arpeggiator takes it. The original
pitch is remembered before transpose. MIDI routing stays the same. Super
must receive the note from the DAW, and its window needs focus for the
shortcut. If your DAW took focus, click back in Super before pressing **`/`**.

**Keep trigs selected with Space.** With KEYBOARD CAPTURE on, hold one or more trig keys (`1–8` or `Q W E R T Y U I`),
tap **Space**, then release the keys. A dashed ring marks each selected pad. Use the arrows to transpose the
group or turn a knob to set parameter locks. **Esc** clears the selection. Right-click a pad to add or remove it.

If your keyboard misses some combinations, add one trig at a time. Hold `6`, tap Space and let go, then repeat
with `7` and `8`. Each press adds to the selection. **Space goes to the DAW whenever no trig key is down**,
even with pads still selected. Modified Space shortcuts also pass through.

**New trigs remember the pitch you set with the arrows.** Hold a trig and press Up or Down to move it a semitone,
or Left or Right to move it an octave. Tap another pad to place a trig at that pitch. If you edit several trigs
together, the last one in pattern order sets the pitch. Each track starts at C4 and remembers its own pitch until
you use the arrows again, play a MIDI note on that track or set a pitch with capture off.
This setting lasts for the life of the plug-in instance.

#### LFO displays

**HALF on the LFO tabs.** With INTL off, the ramp keeps its full outline, including the
drop to zero at the midpoint. In HALF the dot stops at the tip, at the top for RMP and
the bottom for IRMP. In ONE the dot continues along the zero line.

**INTL on the LFO tabs.** Choose the TRI wave and TRIG mode. Set MULT to 4X, SPD to 64 and DPTH to 36.
With INTL at 0 the dot follows the wave. Turn INTL up and the waveform itself scrolls
left. The line falls to zero wherever INTL cuts the modulation. Play a note at INTL 4
for about two cuts per cycle, then at 8 for about four.

The graph previews one cycle using the current speed and INTL timer, including locks,
retriggers and host modulation. A stopped wave or HOLD shows one second of pulses at
the current or sampled level. If more than five pulses would fit, the graph zooms in
to show five. To keep fast motion legible, the wave starts at a fixed phase from 4 Hz
and the cuts line up with an opening edge above 12 Hz.
In POLY, HOLD draws each voice's pulses separately. The newest voice is brightest.
The graphs update while the host processes audio.

**LFO destinations.** Each tab names its destination. For example, `LFO1 SPD` above LFO3 means
that LFO3 controls the speed of LFO1. Click the caption to select its source tab. Hover over the
caption or tab to see the depth and highlight the target. An underline points to a target on
another LFO tab. Dragging from the small circle still assigns the LFO.

The pink numbers below a dial identify all the LFOs assigned to it with nonzero depth.
Hover over the dial or its numbers to see their depths together. A dim caption means zero depth. A line through a
caption marks an unused synth slot or a MIDI destination, which Super cannot drive. `PTCH`
shows the pitch range.

**Read the dial from the inside out.** The needle stays at the kit value during playback.
Amber ends at the playing lock, violet at the value after host modulation. The outer pink arc
starts where the LFOs take over. Its moving dot shows the result of all three LFOs on that
control, with the instrument's limits applied after each addition. When the LFOs cancel, the
dot returns to the start of the arc. The number under the dial stays readable as the dot moves.

For example, set FILT BASE to 24, lock a trig to 58 and add 24 with a Bitwig modulator.
While that lock plays, the amber dot marks 58 and the violet dot marks 82. Route all three
LFOs to BASE to see one pink arc starting at 82 and three numbers below the dial.
In POLY the display follows the newest voice. A closed LFO gate contributes no movement.

The captions follow playing locks and changes to PAGE, DEST and DPTH from other LFOs.
Holding or latching trigs shows the assignments being edited. Each field uses the first held
lock for that field, or the kit value if none of those steps locks it. The live arc hides
when the lock being edited differs from the one playing on that dial.

#### Pattern length and navigation

**Switching tracks keeps the current SCALE page.** If you're on page 2 of 4 on track 2, switching to track 1
keeps steps 17–32 on the pads. In **PER TRACK**, a pattern too short for that page opens on page 1. Super
remembers your place for the next track that has that page, unless you choose another page first.
Each new editor window starts on page 1.

**Extending a pattern.** Increase **LEN** or click a page past the end in **SCALE**. With **PATTERNS** set to
**ALL TRACKS**, each of the six tracks copies its own steps into new 16-step pages. Pages 2 and 3 copy page 1.
Page 4 copies page 2. Trigs, pitches, chords, parameter locks, swing and slide go with the steps.
Super checks each track separately and keeps any page that already has a trig or a lock. A NOTE OFF alone
allows the copy and stays in place. Shortening a pattern keeps the steps beyond the new end. One undo reverses
the whole length edit. In **PER TRACK**, only the selected track changes.

**Every list works as a menu does**: a click opens it and a click on a line picks, or the press is held, dragged to
a line and let go there; let go elsewhere, nothing is picked. The machine's name does so since 0.17.0; the boxes'
lists (IN, ROUTING, AUTO CH, an arpeggiator's MODE and PLAY, TRIG POS, SCALE, KEY and the rest) and the LFOs' TRIG
and WAVE (whose list a double-click on the value opens: hold its second press) since 0.17.1. A box of a list is no
longer dragged to change it; a scroll still turns it.

**KIT** shows the number of the kit being played. Click it for kit memory, SysEx files and user waveforms.
The main menu at the top left has the same commands.

### The kit memory, patterns and SysEx

The parameters are the kit being played, as the unit's current kit is. Beside them the plug-in keeps the unit's
memory of 128 kits, each in the unit's own 698 bytes, so a kit dumped from a Monomachine goes in and comes out
byte for byte. Each pattern dump carries all six tracks together.

**Pattern dump versions 2–6** work in files and over MIDI. Since 0.30.0 Super converts older dumps on
import, including the chord lists, arpeggiator settings and scale keys on the synth and MIDI tracks.
Exports and replies to pattern requests always use version 6 (OS 1.3x).

**In Bitwig, use the file commands in KIT.** In Bitwig Studio 6.2 Beta 3,
notes and CCs reached the instrument from a CLAP note effect on the same
track. None of the 15 SysEx messages reached it. See [Accuracy](#accuracy)
for the routing tested.

**Imported chords** can have more notes than the editor lets you enter.
Super keeps the original chord list and masks through unrelated edits,
including entries the unit skips. Changing the chord notes rebuilds the
list in step and track order. A hardware dump holds up to 192 extra notes
across the six tracks. Save the project to keep edits beyond that limit.

#### Import a selection

Open **Import SysEx…** in **KIT** or the main menu. Super starts with all
valid dumps selected at their original numbers. The three tabs show how many
kits, patterns and waves will be imported. A dot in a destination menu marks
an occupied slot. **Result** shows what will be replaced.

For example, to bring **A01–A08 into F01–F08** with their sounds, follow
these steps.

1. Click **Deselect all**. In **Patterns**, click the A01 row and Shift-click
   A08. Click **Use highlighted**. For individual items use the checkboxes.
2. Choose **Place selected patterns → Start at F01**. Placement uses source
   order and stops at H16. You can also set each destination separately.
3. Keep **Include linked kits** on. In **Kits**, choose **Place selected kits
   → First available slots**, a starting number, or individual destinations.
   The automatic choice skips stored kits, the playing kit and numbers still
   needed by other patterns. Each shared kit comes in once. Check the updated
   links in **Patterns**.
4. Review the replacements. If **Load kit after import** is offered, leave
   it checked to play that kit and replace unsaved edits. Clear it to keep
   the working sound. Click **Import**. The entire selection is one undo step.

The load option shows the actual kit number. A new link for track 1's
playing pattern takes priority. Otherwise Super offers to load a single
imported kit or refresh a replaced playing slot. If you keep the working
sound, saving or exporting it later can overwrite the kit in that slot.

**Select all** and **Deselect all** cover the whole file. **Use** and **Skip**
below the table work on the visible tab or the highlighted range. Turn off
**Include linked kits** to skip a kit that a selected pattern uses. Kits
selected separately still come in. Moving one rewrites the links of the
imported patterns that name it. Existing patterns keep their numbers.
Replacing a kit can therefore change their sound.

If a kit stays out of the import, its patterns keep the original kit number.
Super identifies missing kits and shows when an existing kit will be used.
Two items cannot share a destination. Super also blocks a move that would
assign a different incoming kit to an unresolved reference. Adjust the
marked destinations or skip the conflicting items.

The last valid dump for a repeated source slot wins. Super reports skipped
messages and short dumps. A short dump updates only the supplied part of a
slot. A pattern ending before its kit number keeps the destination link.
File import ignores commands such as Load Kit and Save Kit. Waveforms go
to their original slots. Use [DigiPRO Manager](#digipro-manager) to move them.

#### Export and compatibility

For kit, pattern and bulk files, Super checks the actual data it will write.
If a limit applies, choose **Cancel** or **Export Anyway**. Cancel leaves
both the file and kit memory unchanged. Save the project or a Super preset
to keep everything.

| What the review flags | What goes into the file |
|---|---|
| More than 62 lock rows across the six tracks | The first 62 in track, page and parameter order. Reserved and imported MIDI rows count. The review names the omitted rows. |
| More than 192 extra chord notes | The first 192 in step and track order. The review lists the omitted pitches by track and step. |
| Different lengths or speeds | All six tracks take track 1's length and speed. A ½× or ¼× speed becomes 1×. |
| Extended Ranges | The active knob and lock positions and first 16 ARP steps. The other range, range switch and filter tracking amounts stay in the project. The review also shows swing and ARP timing changes. |
| Missing or unlinked kits and unsaved sounds | A pattern carries a number. Unlinked patterns use the playing kit number. A requested missing kit is exported as a default kit. |
| DigiPRO user waves | Kits and locks carry slot numbers. Use **Export User Waveforms as SysEx…** separately. The review lists known user slots and warns when modulation could select others. |

**KIT** and the main menu offer the same file commands. For single and
bulk exports that include the playing kit, Super saves it to its slot in
one undo step after a successful write. If the playing kit changes during
review, the file still contains the reviewed sound and Super leaves the
kit memory alone.

  - **Export Kit as SysEx…** writes the playing kit, including unsaved edits.
  - **Export Pattern as SysEx…** writes the dump of the pattern the editor shows.
  - **Export Bulk SysEx…** writes one `.syx` file. Choose **All Kits and Patterns** for all 128 kits
    and 128 patterns. For a range, choose **Kits** (1–128), **Patterns with Kits** or **Patterns Only**
    (A01–H16). Both endpoints are included. For example, A16 to B03 exports four patterns.
    **Patterns with Kits** includes each referenced kit once. A pattern with no link uses the playing kit.
    Kits go first in slot order, then patterns in bank and number order.
    - **Empty slots are included.** Importing the file replaces the matching slots at the destination.
      Export user DigiPRO waveforms separately.
  - **Load Kit…**, **Save Kit As…** and **Clear Kit…** use the same grid on
    macOS, Windows and Linux in 1.0.1. Blue dots mark saved kits. Click a slot,
    type 1–128 or use the arrow keys, then press **Enter** or click the
    action at the bottom right. Loading replaces unsaved changes to the
    playing sound. Clearing a saved kit leaves the playing sound alone.
    Replacing or clearing a saved kit asks for confirmation. **Esc** cancels
    the confirmation or closes the grid. The same grid handles pattern links.
  - **[DigiPRO Manager…](#digipro-manager)** opens the 64 slots even when all of them hold factory waves.
    **Export User Waveforms as SysEx…** and **Erase User Waveforms…** work on all user slots at once.

#### MIDI and playback

- **From MIDI** (where the host passes SysEx to a plug-in; the answers go out on the plug-in's MIDI Out), the
  unit's own messages: a kit's dump (ID `52`) goes into the memory at its number and is not played until loaded,
  as on the unit; **load kit** (`58`) puts a kit of the memory into the parameters; **save kit** (`59`) puts the
  parameters into the memory; a **kit request** (`53`) is answered with the dump of the memory's kit (a new kit
  where nothing was put). A **pattern's dump** (`67`) is taken at its number, a **pattern request** (`68`) is
  answered with the pattern as it is now, and **load pattern** (`57`) sets PATTERN BANK and NUMBER. A **DigiPRO
  waveform's dump** (`5d`) is taken into its place and a **waveform request** (`5e`) is answered for a place that holds
  a user's waveform (none for the factory's, as on the unit).
- **What a pattern's dump holds**: for each track its AMP, FILT and LFO trigs, NOTE OFF and trigless steps, pitches,
  chord notes, the parameter locks of its seven pages, its swing track, its slide track and its arpeggiator with
  the rhythm track. The dump also holds the pattern's length and speed, TRANSPOSE settings, swing amount and
  kit. The plug-in keeps the MIDI tracks as received and sends them back out with the pattern.
- **A pattern's kit.** Imported and manually linked patterns can name a stored kit. At a queued
  change the outgoing arpeggiators get their last clock, then the new kit is
  ready for the first step. In PER TRACK, track 1 chooses the kit. A link to
  the current kit preserves unsaved edits. A link to a different stored kit
  replaces them. An unavailable kit leaves the sound alone.
  - **Empty patterns.** If the queued pattern has no synth trigs or stored
    MIDI trigs, it takes the current kit number. A note-off alone does not
    count. Selecting the pattern directly, including with CHANGE at NOW,
    follows its stored link even when empty.
  - Patterns created in Super start without a link. An export gives them
    the current kit number in the file. Importing that file brings the link
    back. Loading a kit by hand leaves the pattern's link alone. Reopening
    a project restores its working kit, including unsaved edits.
- **What you hear on load.** The controls and routing change when the kit
  is selected. Each sounding synth keeps its machine, sound targets, LEVEL
  and MULTI ENV until its next note or AMP trig. A release, FILT or LFO
  trig alone leaves that sound in place. Edits and locks still reach the
  controls they change. A lock on the new attack wins over the kit.
  In POLY the six physical voices take the change separately as they play.
- **What a kit holds**: each track's machine, its seven data pages, level, key tracking, outputs and input, all of
  KIT ASSIGN (the joystick's rows with MIRR, VEL, KEY), PORTAMENTO and the LEGATO trigs, TRIG POS, MULTI MODE with
  the split, and MULTI ENV. The kit keeps all six tracks' MULTI ENV settings, including
  PORT. Fields without controls, such as the kit's name, the MIDI tracks' page and TIMING,
  stay as they came and go back out with the kit.
- Every machine of the unit loads as itself (since 0.15.0; before, GND GND, SID 6581 and the four DigiPRO ones
  loaded as a GND SIN at level 0). A kit naming a machine number the unit does not have loads that track empty.
- The channels, ROUTING, POLY, the mutes and everything of the patterns are not the kit's, on the unit or here.

### Extended Ranges (experimental)

Click the display with **⌥** at the top left, then choose
**Extended Ranges (experimental)**.
It starts off and applies to all six tracks in this instance. Precise Values
shows the new units. You can type a physical value such as `-50%` on DFB.

**Lower your monitoring level before opening a 0.28.0 patch with positive
chorus feedback.** The wet signal can be much louder in 0.28.1 and later, especially
near +99%. Delay feedback can still exceed unity and DYNAMIX can add 48 dB.

Starting with **0.29.0**, Normal and Extended remember their own settings.
The **first switch** matches the current sound as closely as the new ranges
allow. For instance, CHORUS FB at **−50.0%** starts at **−50.0%** in Extended.
Set it to **+70%** there, switch off and Normal recalls **−50.0%**. Switch
on again and Extended recalls **+70%**. You can undo the switch as one edit.

- **Knobs and locks.** Each mode keeps its own six machines, knob positions,
  mixer, assignments, pattern selection, speed, swing amount, transpose and
  arpeggiator settings. A step can have a different lock in each mode, or a
  lock in just one. Adding or removing a lock changes only the selected mode.
  A held lock follows the destination pattern when you switch during playback.
- **Automation.** Both groups are always available to the host. A change to
  an inactive lane updates that mode in the background. It leaves the sound
  playing and its locks alone. The editor and remote controls address the
  selected mode. Live modulation stays on its own lane and is never written
  into the saved knob value. An automation value received before the first
  switch takes precedence over the initial conversion.
- **Shared pattern data.** Notes, trigs, chords, pattern lengths, slide and
  swing masks, and arpeggiator rhythm and offset steps are shared. So are
  saved kit slots, pattern-to-kit links and user waveforms. Loading a stored
  kit applies its knob positions to the selected mode.

When opening an older Extended project, the first switch to Normal rounds
locks and stepped values to the nearest available stop. For example, positive
chorus FB starts at about −0.8% and ½× or ¼× speed starts at ¾×. The
original Extended values remain available when you switch back.

#### Shared controls

| Page | Extended behavior |
| --- | --- |
| EFX delay | DFB goes from −99% to +198.44%. Position 64 is off and 96 is unity. Negative feedback flips successive repeats. Both sides of DSND reach full send. DBAS ranges from off to about 18 kHz. |
| EFX time | DTIM reaches two whole notes. The longer divisions include dotted and triplet times. Long echoes use a lower sample rate and lose some high frequencies. |
| EFX tone | SRR reaches 250 Hz. EQF runs from about 15 Hz to 20 kHz and EQG cuts to about −60 dB. |
| AMP and FILT | The shortest ATK takes one 16-sample block, about 0.36 ms. AMP DEC and REL, FILT DEC and MULTI ENV falls reach about 1.5 ms. Long settings retain their hold positions. AMP HOLD reaches eight whole notes. |
| Mixer | AMP VOL and TRK LV reach unity. PAN is balanced at 64. |
| KEY | Click HPF or LPF to enable tracking, then drag vertically on its percentage for −100% to +200%. Click again to disable it. With HPF tracking off, FILT BASE at zero bypasses the high-pass resonator. |

#### Effects

| Machine | Extended behavior |
| --- | --- |
| FX CHORUS | FB ± spans −99% to +99% with zero at 64. DEL reaches 50 ms, SPD 16 Hz and WID 180°. |
| FX FLANGER and PHASER | WID spans −180° to +180° with either channel leading. FLANGER DEL reaches about 45 ms. |
| FX REVERB | DEC spans 50 ms to 20 s at positions 0–126. Position 127 freezes the six delay lines. Turn DEC down to resume. HP goes from off to about 18 kHz. GATE reaches 8 s at 126 and stays open at 127. |
| FX DYNAMIX | ATK and RMS span 0.05–200 ms. REL reaches 2 s and THRS reaches 0 dB. GAIN runs from −24 to +48 dB with unity at 64. |
| FX RINGMOD | WAVE reaches a pure square at the top. |

CHORUS, FLANGER, PHASER, DYNAMIX and REVERB reach wet only at maximum MIX.
On CHORUS, a newly assigned machine starts at zero feedback. Double-click FB ±
to reset it. With full Extended Ranges, the first wet tap now has the same
level for positive and negative feedback of equal magnitude. Positive
feedback preserves polarity. The output after sample-rate conversion is
bounded at full scale in this mode. Strong feedback can still clip.

#### Synthesis

TUNE spans one octave each way on machines that have it. The signed sweep
rates below reverse direction below 64 and stop at 64.

| Machine | Extended behavior |
| --- | --- |
| GND NOIS | ST reaches full separation with STON on. RED reaches pure red noise. |
| SWAVE SAW and PULS | The outer unison voices reach ±100 cents. SAW SUBX reaches a fully octave-down sub. PULS PWAD runs at ±16 Hz. |
| SWAVE ENS and DPRO DENS | PCH2–4 reach ±24 semitones, retaining OFF and the pure intervals. CHRL reaches fully wet and CHRW removes all crossfeed at maximum. |
| SID 6581 | Internal MFRQ spans about 8 Hz to 8 kHz. PW covers 0–100% duty at rest and PWAD runs at ±16 Hz. |
| DPRO WAVE | WP covers the full window. WPM runs at ±8 Hz. Internal SFRQ is off at 0, then 1–500 Hz. SID and WAVE retain the previous-track pitch source. |
| DPRO BBOX | STRT reaches the last playable pair of samples in each drum. PTCH spans ±36 semitones. RTIM runs from 2 s down to about 2 ms. |
| DPRO DDRW | BR1 and BR2 reach two bits, then a one-bit sign quantizer at 127. TIME reaches about eight whole notes. WID reaches ±100 cents at center MIX. |
| VO-6 | VOC1 spans about 100–1,200 Hz and VOC2 about 300–4,000 Hz. CLEN adds up to 2 s. CVOL can mute a consonant that responds to it. |
| FM+ STAT and PAR | The listed ratios gain 5, 6, 7, 8, 10, 12 and 16. STAT 1FIN spans 0.5–2×. TONE goes down to about 2 Hz. |
| FM+ DYN | 1FRQ reaches 4× and 2FRQ reaches 8×. 1FEN has symmetric positive and negative offsets. 1VEN can fall faster. |
| FM+ envelopes and feedback | STAT 1FB and DYN 2FB span about ±3.12 radians. Operator envelope falls reach about 3 ms. High operator rates are limited just below half the internal sample rate. |

#### Modulation and timing

* **LFO 1–3** gain slow fractional speeds and dotted and triplet divisions.
  INTL can take up to about eight whole notes for a full on/off cycle.
  DPTH runs from full reverse at 1 through zero at 64 to full forward at 127.
  Position 0 stays off for unused LFOs in existing kits.
* **VEL, KEY and JOY** have twice the sensitivity on non-pitch assignments.
  Pitch assignments retain their musical ranges. Click **BEND ▾** to set
  the first right and left joystick rows to pitch, including three, five or
  six semitones. Those three presets use the seven-semitone destination
  with ADD of ±27, ±45 or ±54. The slider still edits the destination.
* **ARP** has up to 384 MIDI clocks per step. LEN offers 1–12, 16, 24, 32
  or 64 steps. The four tabs above the offset lane select pages of 16.
  Click a cell to toggle a rest and drag in the lane to draw offsets.
* **SCALE** adds ½× and ¼×. **SWING** runs from 20% to 80% in two-point steps.
  Position 15 gives straight timing. Below 50%, selected steps sound early,
  including on a loop. The first step after a start, seek or pattern change
  plays on time if its early trigger would have preceded the change.

#### Projects and SysEx

**Use Super 0.29.0 or later to reopen a project or preset with both modes.**
Super writes state version 17 once you switch ranges or send a value to the
inactive mode. It saves both sets of controls and locks, the selected mode
and the assignment of the original host parameter IDs. Older projects keep
their existing automation on the mode that was selected when saved. When
a host explicitly loads a preset, the current song keeps its lane assignment.

Without a second set of settings, Super can still write versions 13 and 14
for Normal and 16 for full Extended or retained extended data. A 0.27.0
project saved with the switch on opens with **bipolar chorus only** and its
original gain law. Switching off and on upgrades it to the full ranges while
preserving its bipolar FB position. Projects from before 0.27.0 open in Normal.

**LFO slides from SysEx.** Several lock values can select the same entry in an
LFO list. A slide between two entries can sound different depending on the exact
values. Super keeps those numbers when you copy a step, a page or a track and when
you switch ranges. Changing the entry or erasing the lock discards its old number.
If a pattern needs the exact numbers, the project adds an optional record inside
its pattern data. Use 0.32.0 or later to recall those slides exactly.

**Long chords from SysEx.** The panel still lets you add five notes to the
step's own pitch. Super can play and copy up to 127 extra notes from a dump.
It recovers them from the original image when the first five still match.
Copies and edits that need more data add an optional record. Use 0.32.1
or later to recall them. The state version and automation IDs are unchanged.

Kit and pattern SysEx carry the hardware knob numbers and the first 16
arpeggiator steps. They omit the other mode, the switch and tracking percentages. A ½× or ¼×
pattern exports as 1×. Save a Super project or preset to recall the complete
sound. The experimental mappings are original to Super.

### Precise values

The knob keeps its original number. The second line shows what the setting
does. For example, on SID 6581, PW at 32 reads **25.0%**, PWAD at 64 reads
**1.35 Hz** and MFRQ at its centre reads **523 Hz**. The host shows the same
detail in parentheses. **Hide Precise Values** in the main menu hides these
readouts across instances. A host that supports text entry can still use
units such as `25%`, `523 Hz`, `-12 st`, `4 hits` or `10 bits`.

| Control | How to read it |
| --- | --- |
| SID 6581 | PW is the positive part of the pulse cycle before the PWAD sweep. It falls to zero at 64 and rises again. Typing a percentage keeps the current half of the sweep where possible. MFRQ is the internal modulation rate. PRCH takes pitch from the preceding track. |
| VO-6 | VOC1 and VOC2 are the vowel's target formant frequencies. VOIC shows the noise share. CLEN is the extra time the selected consonant uses, CVOL its gain. A control the consonant ignores reads **unused**. |
| DPRO WAVE | WP locates the window between two waves. WPM gives the rate of its sweep. SFRQ gives the internal sync rate rounded to whole processing blocks. |
| DPRO BBOX | PTCH is relative to 64. STRT is the fraction of the sample skipped, up to 49.6% before rounding. RTRG counts the first hit too, with **loop** at 127. RTIM is the gap between hits. |
| DPRO DDRW | MIX shows the share of WAV2. WID gives the two pitch offsets in cents, widest in the middle of MIX. TIME is the fade on changing waves, rounded to blocks at the current tempo. BR1 and BR2 show the effective bit depth inside each voice. |
| GND NOIS | TUNE changes the pitch used by key tracking and the next track's PRCH. The noise source itself has no fundamental pitch. |
| AMP PAN | The dB value is the difference between the two channel gains. At the nominal centre the right channel is about 0.1 dB louder. |

ARP SPD shows one step and LEN shows a full pass through the rhythm track.
MULTI ENV shows attack time, decay and release time to −60 dB from full
level, and sustain gain. Decay stops at sustain. A pitch assignment's ADD
shows its reach at full input. SPLIT KEY uses C4 for MIDI note 60.

Each of the six track strips shows its LEVEL gain beside the stereo meter.
The dB readout follows host modulation and shows the value being edited
during a drag. Double-click the number to type a level in dB. You can also
type units by double-clicking a value on the SYN page.

Switches, wave names, intervals and ratios keep their existing labels.
HPQ and LPQ stay in knob steps because the resonance depends on the
moving cutoff. LFO DPTH and assignment ADD stay in steps for destinations
other than pitch. Their effect depends on the target and its current value.

### SID 6581, the DigiPRO machines, GND GND

Added in 0.15.0 from Mono Extra, whose cores they are, file for file.

- **GND GND** makes no sound and has no knobs of its own.
- **SID 6581** runs twelve times oversampled: triangle, saw, pulse (PW, with PWAD's sweep), the chip's combined
  waveform or noise, with ring modulation and sync by MFRQ's oscillator or by the pitch of the track before (MSRC
  at PRCH).
- **DPRO WAVE** plays one of 32 waveforms; WP slides its window on into the next one and WPM sweeps it; SYNC
  restarts it at SFRQ or at the pitch of the track before.
- **DPRO BBOX** plays one of 24 drum samples, picked by the note, with STRT, a pitch of its own (PTCH and the
  pitch's modulation; it ignores PORT and TUNE) and RTRG's retriggers.
- **DPRO DDRW** has two voices on Digibank waves, WAV1 and WAV2, detuned by WID and mixed by MIX; a newly picked
  wave fades in over TIME, and BR1 and BR2 reduce the bit depth of each voice.
- **DPRO DENS** has four voices of one Digibank wave at PCH2-4's intervals, with ENS's chorus.

The knobs that are lists on the unit (SID's WAVE, MOD and MSRC, WAVE's WAVE and SYNC, the Digibank's waves by
name) read as those entries; typed, an entry's name sets it.

### DigiPRO Manager

Open **KIT → DigiPRO Manager…** or use the main menu. All six tracks and
both ranges share these 64 slots. DDRW's WAV1 and WAV2 and DENS's WAVE
play the user wave wherever you see an amber dot. The other slots play
their factory waves. Select a slot to see one cycle at a larger scale.
Each graph scales to its own peak for visibility.

| Action | How |
|---|---|
| Listen | Double-click a slot, press Return or click PLAY. C2 through C5 change the pitch and play the wave. STOP fades it out. |
| Browse by ear | Turn on AUTO, then click slots or use the arrow keys. Esc closes the manager. |
| Load or replace | Choose LOAD or REPLACE, or on macOS drop a DigiPRO `.syx` file onto a slot. If the file contains several valid waves, pick one. Super asks before replacing a user wave. Kits, patterns and the other waves in the file stay out of this operation. |
| Rename | Click RENAME or double-click the large name. Enter one to four printable ASCII characters. Return saves and Esc cancels. |
| Move or swap | On macOS drag a user wave onto another slot, or on any system click MOVE and choose the destination with a click or arrows and Return. Esc cancels. A factory destination leaves the original slot playing its factory wave. Two user slots exchange their contents. |
| Save one wave | EXPORT writes a single SysEx dump with the current name and slot number. |
| Erase one wave | Click ERASE or press Delete and confirm. The slot plays its factory wave again. |

**Kits, locks and automation keep their slot numbers.** For example, moving a
user wave from 03 to a factory slot 12 makes any kit pointing at 03 play
the factory TRI. To hear the moved wave in that kit, select 12. Each edit
is one undo step in hosts that support CLAP undo. The bank is saved in
the project. The selection and preview settings stay in the open instance.

The preview plays a dry DDRW voice for 0.8 seconds through A/B. It uses
the actual wave level and bypasses the six tracks, effects and sequencer.
Super suppresses preview when the host signals offline rendering. A live
recording of A/B includes whatever you audition.

Use **Import SysEx…** for any selection of a bank in its original slots. **Export User
Waveforms as SysEx…** writes every user wave in slot order. **Erase User
Waveforms…** restores all 64 factory slots after confirmation. A waveform
dump from a Monomachine or Elektron's C6 supplies the cycle and its nine
band-limited copies. Super keeps all 2,044 words. Convert WAV audio to
DigiPRO SysEx before importing it.

DDRW and DENS show the four-character name, or USER for a blank name.
Typing a name selects the first match, ignoring case. Numbers still set
the raw knob value. Projects with user waves use at least state version
14, supported since 0.24.0. See [Extended Ranges](#projects-and-sysex)
for newer formats.

### VO-6

The unit's voice machine: a pulse and noise through four formants, with a consonant in front of the vowel at each
trig. Its SYN knobs:

- **VOC1, VOC2**: the first and second formant, which between them make the vowel.
- **V-SW**: ON from 64 up, the vowel sounds after the consonant; OFF, it is cut short, for words that end on a
  consonant. With no consonant the vowel sounds either way.
- **VOIC**: from a voice (the pulse) to a whisper (noise).
- **CONS**: the consonant, one of `-` (none), B, D, F, G, H, J, K, L, M, N, P, R, RR, S, SJ, T, TJ, TH, V, Z. The
  knob's value is shown as its name, and a name can be typed.
- **CLEN, CVOL**: the consonant's length and volume, for those that have them.
- **TUNE**.

A trig starts the consonant; while it sounds, the formants and the pitch stay where the last vowel left them. The
machine follows the track's AMP envelope: once that has fallen away, the vowel does too.

## How it behaves

- **Control timing.** Audio, MIDI, automation and the sequencer share a 44.1 kHz
  clock. Each DSP works in blocks of 16 samples. Super initializes at sample 0,
  then takes the first regular control update at the end of samples 16–31 and
  another every 32 samples. An event received by the last sample of an update
  block affects that block on tracks 1, 2, 5 and 6. Tracks 3 and 4 receive the
  same update one block later. Start-up and a change of POLY voice layout
  initialize the new voices immediately.
- **LFO slides.** The sequencer advances the slide on its own clock. Each LFO
  takes the most recent target at the next knob slew, every eight control
  updates (256 samples, about 5.8 ms). Direct edits still take effect at the
  next control update. INTL checks its gate every 64 samples.
- **SID and WAVE with PRCH.** Track 1 follows track 6's pitch. Track 4 follows
  track 3's. The two transfers alternate. Each pitch is two blocks old when
  it arrives and stays for a second block. Audio on NEIBOR follows its own path.
- **Audio input.** The table shows where each track reads the input in engine
  samples. A positive offset reads a later sample. RINGMOD's EXT is measured
  from that same track's INP A+B.

  | Track | 1 | 2 | 3 | 4 | 5 | 6 |
  |---|---:|---:|---:|---:|---:|---:|
  | INP relative to track 1 | 0 | 0 | +16 | +5 | +5 | +5 |
  | RINGMOD EXT relative to INP | +8 | +14 | +3 | −1 | +4 | +9 |

- **Host delay compensation.** The fixed latency report includes the 35 samples
  needed to collect the input, 32 for the stereo transfer and, where needed,
  the two sample rate converters. It is **67 samples at 44.1 kHz, 161 at
  48 kHz and 321 at 96 kHz**. Neither routing nor machine changes affect it.
  The buses and track 3's NEIBOR signal cross from the first group to the
  second in two blocks. In 6xMONO the first group's audio takes one block to
  cross. Filter phase and effect tails belong to the sound.
- The state holds every track's parameters and patterns, and the kit memory. States from earlier versions
  load with their original settings. Before 0.12.0 the state had no kits in memory. Before 0.13.0 no pattern
  named a kit.

## Differences from the hardware

- **Assigning a machine directly still starts it at once.** The unit waits for the track's next note-on.
  Super sends a trig at the next control update, with the same one-block offset
  for tracks 3 and 4 as for notes. An effect needs no note.
- **An effect starts with an open envelope.** Super's host parameter defaults for FX are DEC and REL 127.
  **RESET TRACK** uses the unit's 64 for both. Selecting a machine by name keeps the existing values.
- **A machine change can depend on what played earlier.** Since 0.31.0 Super carries the previous
  machine's working values and the right filter's history across a change. Some switches can still
  sound different from the unit. See [Accuracy](#accuracy).
- **Effect tracks.** A kit change to or from an effect applies immediately.
  This keeps the audio path open even when the effect has no steps.
- **A kit with MULTI MODE at SEQ START or SEQ TRNSP** plays as ALL TRK (those two are not built); it goes back out
  as it came unless MULTI MODE is moved. **A TRIG POS aimed at a MIDI track** loads as OFF.
- **SysEx** covers kits, patterns and user DigiPRO waveforms. Super does not read or write songs or global
  settings. File import lets you choose kit and pattern destinations. Incoming
  MIDI dumps go to their original numbers. MIDI requests are answered without a review window.
- **Manual kit selection.** On the unit, loading a kit also assigns it to
  the playing pattern. Super keeps the existing link until you change it in **PATTERN**.
- **A pattern's dump has 62 lock slots for all six tracks**, as the unit's pattern has. Here each track can lock
  all 56 parameters; of more than 62 locked parameters in a pattern the last (by track, page, parameter) are left
  out of its dump. The dump's length and speed are track 1's (at PATTERNS = ALL TRACKS all six have the same).
- **A row of JOY R or JOY U edited with its MIRR on and the stick off centre** leaves the direction across with the
  stick's value until the stick next crosses to that side, so the two rows cancel each other meanwhile. The unit
  does this (its setter hands the first direction's value to the second), and so does the plug-in.
- **TRANSPOSE at PER TRACK** is that of track 1's pattern for all six; SWING is each track's own pattern's.
- **SUPER COPY acts on the pattern playing** of the track whose cell was right-clicked, as the unit's does. It is
  chosen from a menu rather than by holding a key, and the unit's UNDO is the host's.
- **No arpeggiator for the MIDI tracks** (there are none yet). In POLY the arpeggiators work since 0.14.4.
- **An arpeggiator's first note on track 1 or 4 opens MULTI ENV**, as on the unit: the OS writes its "first note"
  mark where the DSP of tracks 1-3 or 4-6 reads MULTI ENV's command.
- **Long chords.** The step sends up to 128 notes including its root. On a
  held chord the arpeggiator inserts the first 31 and counts the remaining
  keys, as measured on the OS. Super bounds later insertions to that track.
- **Swing follows the host's clock to the sample**, as the unit's own clock does; the unit on an external MIDI
  clock rounds it to clocks.
- **The song's transposes** (a song row's, which the unit adds) are not built: there are no songs yet.
- **One pattern for all six** uses six sequencers running from the same clock. In **ALL TRACKS**, extending the
  pattern and using the pattern grid's CPY and PST affect all six tracks.
- **MIDI releases.** Super keeps AUTO TRACK note 127 separate from track 1's
  key list. Releases follow the original destinations through edits to EDIT
  TRACK, MULTI TRIG, the split, mutes and TRIG POS. Repeated presses on one
  MIDI channel and key release newest first. The first six presses can have
  different destinations. Further repeats share the sixth until released.
  When held keys play the same pitch, a pending transpose waits until the
  last release. These safeguards avoid notes the OS can leave sounding.
- **With a LEGATO trig off, two keys pressed in the same 32 samples can lose the first one's trig.** The unit
  writes a trig it does not give as "none", which takes back one still waiting for the next frame; so does the
  plug-in. A host that sends a chord's notes at one instant meets this more often than hands on a keyboard do.
- **Releasing keys in POLY.** The OS can ignore a key on the first press
  after entering POLY or miss a release on the old channel after a source
  change. Super clears stale keys on entry and accepts those releases. It
  also ends a previous source's sequencer notes on stop, mute or POLY off.
  A repeated pitch carried out of POLY keeps its original transpose through
  release.
- **From 0.4.0 a key let go no longer retrigs the key under it** (it did, as in Mono Track, up to 0.3.0). A
  project saved before sounds different where it relied on that.
- **MULTI TRIG's SEQ START and SEQ TRNSP, and MULTI MAP, are not built.** On the unit their notes start, restart
  and stop its sequencer, at a step and with a loop of their choosing. The plug-in's sequencers are placed by the
  host's transport and have no transport of their own to start. The DSP's part of them is in: the second pitch
  glide, to the transpose those modes send, at MULTI ENV's PORT speed. Nothing sends that transpose yet.
- Not built yet: songs, the MIDI sequencer, and SysEx for songs and the global settings.
- **DigiPRO Manager** is a plug-in editor with a separate preview voice.
  The hardware's screen and button sequence are different.
- **Timing varies slightly on the unit.** Hardware interrupts can delay a pitch
  update or split a chain of notes across control updates. RINGMOD can start EXT
  one sample earlier on tracks 2 and 3. Super uses fixed timing for repeatable
  playback. See [Accuracy](#accuracy).
- **GND GND** starts in the kernel's power-on state on a new track. After
  another machine the filter and the delay's echoes ring out under it.
- The host supplies step timing. External MIDI clock on the unit can give
  different swing and restart timing.
- The analog stages after the DACs are not modelled.

## Accuracy

### 1.0.2

- The editor test host recorded one begin, 15 value changes and one
  end for a continuous FILT BASE drag in both CLAP and VST3. Replaying
  the start and end values through the host interfaces restored each
  value. VST3 tests also covered consecutive drags between timer ticks,
  interrupted edits, routing switches and a two-step lock edit with
  byte-for-byte state recall. In the Windows VST3 test under Wine,
  1.0.1 sent five parameter refreshes during that filter drag. In 1.0.2
  the refresh waited until release. In a separate VST3 test, one minute
  of simulated playback after release produced no further edits.
- The Windows system dialogs ran on a Windows runner and under Wine.
  Linux tests used the GTK and KDE desktop portal backends on X11 and
  a separate service to check options and reply handling. Both formats exported
  and reimported a kit using a Unicode filename, cancelled selections,
  loaded a waveform and exported individual and bulk data.
- The tests selected all seven effects using both the machine name and
  RESET TRACK. The audio test routed stereo input through each effect to
  C/D with no note played. The macOS comparison against 1.0.1 matched the
  project data and audio of 68 waveform projects and 12 full banks.
- These tests use plug-in hosts. The actual history list and Ctrl+Z in
  Windows Ableton Live still need checking, as do focus, keyboard capture
  and redraws after switching tracks in Live and Reason. Linux DAWs,
  other portal backends and sandboxed desktop sessions remain unverified.

### 1.0.1

- In a Windows VST3 test host under Wine, closing the editor's child
  window lost focus on six of six track switches before the fix. With
  the same window kept open, the diagnostic build passed 60 consecutive
  switches and 12 more during playback. Pixel checks covered every edge
  of the focus outline at six sizes, with capture on, off and after
  losing focus.
- The VST3 view can receive a key release with no character or key code.
  Eight slash taps with such releases toggled capture eight times. The
  tests also covered repeats, mixed native and forwarded events, focus
  loss, silent keys, modified shortcuts and typing into a value field.
  macOS AppKit tests covered the unused keys with capture on and off.
- Both processing builds again matched all 25,344,000 Normal output words
  each against OS 1.32B in emulation. The six tracks keep running. The
  resampler skips the multiply and add loop only when the entire input
  window is silent. Its output matched the full loop on 2,836,621 stereo
  frames, including impulse tails, fractional phases and ring wraparound.
- On macOS, 1.0.0 and 1.0.1 matched project data and 13,759,200 audio
  samples across 68 wave projects and 12 full banks. All 256 additional
  kit exchanges passed. CLAP and VST3 matched 42,186,240 samples across
  the 80 projects at three rates. The project format, 1,596 parameter
  IDs and reported latency are unchanged. The Mac checks included Intel,
  AppKit, ASan, UBSan and clap-trap at 44.1, 48 and 96 kHz.
- Windows x64 modules were tested under Wine with a per-monitor-aware
  test window. Checks covered native and host-forwarded keys, focus loss,
  track changes, edge resizing, wheel acceleration, fractional motion and
  delayed host updates. All 42 comparisons of partial and full animation
  redraws matched pixel for pixel at six sizes. The kit grid and Esc were
  exercised on all three platforms, including X11 on Linux. All six CTest
  checks passed on macOS and Linux in both Release and ASan/UBSan builds.
- In 168 paired VST3 renders under Wine, test build 47 and published
  Windows 1.0.0 matched output hashes and nonzero sample counts at 44.1, 48
  and 96 kHz with 64, 128, 256 and 512 frames. At 48 kHz and 128 frames
  with one active voice, the median of five runs went from 11.19% to 4.15%
  of the buffer duration. This measured processing after warmup with the
  editor closed and logging inactive. Both binaries exceeded one buffer
  on the first cold call in Wine. At the same rates and buffer sizes,
  audio hashes and nonzero sample counts matched in 48 comparisons of
  builds 47 and 48 and 48 more of builds 48 and 49. Native DAW timings
  can differ.
- The Wine tests used bitmap drawing and a fallback font. The Windows
  CI test uses software Direct3D and reads back the image before it
  reaches a physical screen. **Native Windows checks in Ableton Live
  and Reason are pending** for the focus and redraw changes. FL Studio,
  physical touchpad feel, laptop text clarity and a physical Monomachine
  also remain unverified for this release.

### 1.0.0

- The CLAP and VST3 builds of the processing code each matched
  **25,344,000 of 25,344,000 output words** in Normal against both
  DSPs running OS 1.32B in emulation. This check drives the processing
  code directly. A separate host test below loads the plug-in binaries.
  The eight runs include POLY and intact DSP working memory. The limits on
  machine changes, timing and hardware verification below still apply.
- The 0.34.1 and 1.0.0 macOS CLAP builds exchanged 68 wave projects and 12
  full banks. Their saved data and all 13,759,200 rendered samples matched.
  Another 256 kit exchanges preserved all five two-position controls and
  the continuous control under test.
- On macOS those 80 projects also passed a separate test that loaded
  their state into the CLAP and VST3 binaries and exchanged it in both
  directions. The two formats matched across 42,186,240 audio samples at
  44.1, 48 and 96 kHz. This checks Super's state streams directly. Hosts
  still keep their own format-specific project references.
- The cross-format host test loads the two built modules together. It
  checks state in both directions, MIDI mapping, all 1,596 plug-in IDs,
  bus layouts and latency. It compares all six audio channels with notes,
  automated machine changes and input at 44.1, 48 and 96 kHz using both
  32-bit and 64-bit buffers. Including eight additional rate checks,
  **3,216,144 samples** matched per operating system. See [Tests](#tests).
- Windows editor tests cover 100%, 125%, 150%, 175% and 200% host scale,
  including a refused resize, a smaller editor zoom and changing monitors.
  At 125% all **1,179,900 RGB pixels** read back from a DirectComposition
  texture matched the native image and the extracted CLAP and VST3 views.
  This uses a simulated monitor transform on a real Windows runner with
  software Direct3D. A stretched 100% image fails the comparison. The
  test ends before display by the desktop compositor or a physical screen.
- These checks use test hosts and validators. They do not establish
  compatibility with every DAW or test the analog outputs of the unit.
  Earlier Bitwig checks below refer to the indicated CLAP versions.

### 0.34.1

- **Editor.** Offscreen AppKit tests covered all 128 raw positions of each of the
  five ON/OFF dials in both ranges, modulation, typing, step locks and live
  recording. Machine selection and RESET TRACK were checked by click, drag,
  Return and keypad Enter, including undo and redo. The header was inspected
  from 50% to 200% zoom.
- **Keyboard.** The editor received slash key events and the plug-in received
  CLAP notes and MIDI. Tests placed C♯ after capture was turned off and on,
  including a different input channel, ARP and transpose. They also checked
  key repeat, modifiers, text fields, hidden editors and other windows.
  The keycap was checked with capture on, off and unfocused at six
  zoom levels from 50% to 200%.
  These were plug-in tests outside Bitwig. Host focus and keyboard forwarding
  were not tested in a live Bitwig session.
- **Compatibility.** At 44.1, 48 and 96 kHz, 68 projects exchanged between
  0.34.0 and 0.34.1 matched byte for byte and all 8,996,400 audio samples
  matched. The six-track host comparison with emulated OS 1.32B matched all
  25,344,000 output words, including POLY. No physical unit was used.

### 0.34.0

- **File import and export.** Checked 60 local SysEx files at their original
  slots, with kits and patterns relocated, and with just a selection imported.
  The emulated OS 1.32B receiver accepted all 6,616 relocated dumps. Its
  replies matched the exported bytes, including 2,247 patterns whose kit
  references moved with their kits. One file needed a kit number left free
  to avoid replacing an unresolved reference. Two damaged messages were
  rejected. See the [0.32.1 checks](#0321) for the source files and limits.
- **Review and undo.** A separate check covered 25,000 placement plans and
  700 export cases with up to 336 synth lock rows and 48,768 extra notes
  per pattern. The surviving rows and notes and the reported omissions
  matched an independent count. Failed allocations left the project intact.
  Offscreen AppKit tests exercised the controls, menu choices, project
  restore, cancellation, a failed write and a change of sound during export.
- **Playback.** A concurrent test made 1,000 link assignments, imported
  200 banks and checked the kit numbers of 16,000 exported patterns while
  playback changed patterns. The grid also keeps the first linked selection
  made after host activation or reset, before the next audio block.
- **Compatibility.** At 44.1, 48 and 96 kHz, 0.33.0 and 0.34.0 saved
  identical project bytes and matched all 8,996,400 audio samples across
  68 project cases. Another 12 projects with full remapped banks matched
  across both versions, including 4,762,800 samples during pattern playback.
  The six-track comparison with both emulated DSPs, including POLY, matched
  all 25,344,000 output words. No physical Monomachine or live Bitwig
  session was used for these checks.

### 0.33.0

- After renaming and rearranging **1,962 user waves in 33 banks**, every
  exported wave passed through the emulated OS 1.32B receiver and sender
  with identical name, sample data and reply. The test included 969 swaps,
  24 moves into factory slots, single erases and project restore.
- With both the original and rearranged banks, DDRW and DENS matched all
  **25,952,256 output words** in each comparison with both emulated DSPs.
  The separate six-track comparison including POLY matched all 25,344,000
  words. A concurrent test made 250,000 swaps during playback and found
  no partial updates.
- At 44.1, 48 and 96 kHz, the combined output matched the live tracks plus
  the isolated preview on A/B, sample for sample. C/D, E/F and saved
  project bytes stayed identical. These checks used a CLAP test host and
  offscreen AppKit. This version was not tested on a physical Monomachine
  or in a live Bitwig session.

### 0.32.3

These checks used OS 1.32B in emulation and a CLAP test host. They cover
the six audio tracks in Normal mode. No physical MIDI cable, hardware
Monomachine or live Bitwig session was used for this version.

**External clock and swing.** The OS measures incoming clock intervals
in groups of 24. With external sync it schedules each gap between hits
in whole pulses. Half pulses round up. A swung first step waits at least
one pulse if its delay is positive. At 2× and 75% swing, alternating
gaps of 4½ and 1½ clocks become 5 and 2. The playhead keeps advancing
every three clocks, so a track can skip a step or play one twice. Pulses
received during a pause can also rearm a due hit without playing it.
Super follows the host timeline and keeps the fractional gaps.

| Timing check | Result |
|---|---|
| External MIDI clock in the OS | All 13,440 pulses matched the whole-pulse timing calculation across four speeds, 31 swing settings and 48 queued changes. A further 496 randomized changes matched over 87,615 pulses. The emulated MIDI port received all 2,160 test messages and all 2,280 observed audio-track steps matched. |
| Super against the OS's internal clock | The first 172 cases at 125 BPM gave 516 CLAP renders at 44.1, 48 and 96 kHz. All 227,202 step, note and lock events landed at their expected samples, including the sequencer's two-sample lead. |
| Host resets | In 432 comparisons across all three output modes and sample rates, SID and WAVE with PRCH matched fresh playback on all six channels. On 0.32.2 the 216 SID comparisons differed. |
| Audio with the fixed transfer timing | All 128,000 PRCH words agreed with the two source DSPs' pitches at the scheduled blocks. All 6,144,000 output words matched. Six RINGMODs matched at 108,000 EXT taps and 1,728,000 output words. The standard six-track comparison matched all 25,344,000 words. |

**Where the timing varies.** In 210 runs with the main processor and
both DSPs running together, Super's fixed schedule matched 360,948 of
405,950 pitch words after startup. On track 4, all 43,375 differences
occurred when the interrupt read track 3's pitch just before it changed.
In paired tests with seven effects on track 3, the share of differing
track 4 words rose from 0.29% with NEIBOR to 36.9% with INP A+B.
The other 1,627 differences came from the timing of uploads to track 1.
These counts depend on the material and processor load.

RINGMOD takes its EXT position when the machine starts and keeps it
through playback. In 90 assignments per track, tracks 1, 4, 5 and 6
always used the [listed offsets](#how-it-behaves). Track 2 took +13
instead of +14 in 28 cases. Track 3 took +2 instead of +3 in 29.
Super keeps the most frequent timing on each track for repeatable renders.

### 0.32.2

The kit and MIDI checks ran the relevant routines of OS 1.32B on an emulated
main processor. The DSP checks compared Normal mode with two emulated DSPs
using Super's control words and input positions. The transport tests used a
CLAP host harness. A later Bitwig playback check covered AUTO TRACK
releases after switching tracks and a two-key KEY arpeggio across loops,
stops and restarts. No physical Monomachine was used.

| Check | Result |
|---|---|
| Linked kits, same-kit edits, empty patterns and partial trigs | 2,000 kit changes and 3,853 individual track loads. The selection, pending sounds, LEVEL, machine, page targets, LFOs and MULTI ENV matched at all 312,120 track observations. |
| Locks and slides across a kit change | All 83,868 writes matched in two further runs, including LFO list positions and the last slide before a change. |
| Kits in POLY | All 109,656 checks of pending loads and LEVEL, and 6,439 physical voice reloads, matched across all six sources. |
| Pitch bend, mod wheel and breath | 316,160 messages across the individual, AUTO TRACK, MULTI TRIG, POLY and unused channels. All 16,384 bend positions were covered. All 2,949,120 checked JOY assignment values matched. |
| Release safeguards | 19,188 scenarios with 82,896 events left no stuck notes. Of 1,319 earlier arpeggiator replays, 1,316 matched exactly. The other three had two keys playing the same pitch across a pending transpose. Super keeps that pitch until both are released. |
| Transport at 44.1, 48 and 96 kHz | 2,448 renders including timed seeks, stops and restarts, tempo ramps and loops down to one sample. In 2,100 comparisons across buffer sizes, all 1,826,062 observed events and all six audio channels matched sample for sample. |
| Keyboard and sequencer together | 756 held-key and arpeggiator cases at three rates. Another 256 checks at 44.1 kHz covered mixed chords, unisons, TRUE order, partial trigs and SID latching through TRIG POS. |
| Six-track audio | All 25,344,000 standard output words and 12,288,000 more during linked kit changes matched. |

**First-step timing.** No editor or main-thread callback is needed to
load the kit. Saving a project reads a snapshot. If the editor is writing
the kit memory or switching ranges at the same instant, audio continues
and retries the selection at the next opportunity. A concurrent write can
therefore delay a change.

### 0.32.1

The reference was the main processor and DSP code of OS 1.32B running in
emulators. The file tests also used existing factory and user banks and
backups. No physical Monomachine was connected.

| Check | Result |
|---|---|
| 60 distinct local SysEx files, including one previous Super export | All 2,353 kits, 2,347 patterns and 1,922 user waves matched the OS receiver and sender. Both rejected the same two damaged pattern messages. The 528 version 5 patterns were compared after the OS upgrade to version 6. |
| C6 and user waveforms | The converter from Elektron C6 1.51 produced 40 more dumps from generated mono and stereo WAV inputs. All 1,962 names and wave images survived file and CLAP import, save, reload and export. Both DDRW selectors and DENS played every slot tested. All 25,952,256 output words matched the two DSPs. |
| Pattern changes with running arpeggiators | 1,491 runs matched 143,800 MIDI clocks, 4,998 pattern changes, 603,275 arpeggiator calls and 181,712 voice events. A separate 386 CLAP reloads covered chords up to 128 notes. |
| POLY and KIT TRIG | 12,752 note and mode events and 147,456 track frames of PORT and LEVEL matched. With 140 POLY entries, 700 source changes and 140 exits, both MULTI ENV trajectories and all 4,608,000 DSP output words matched. |
| Linked playback, swing and mute | Over 128,677 clocks on an exact timer grid, all 162,274 timer hits, 264,530 lock writes and 201,343 messages matched in their respective streams. This included 40,688 muted step visits and 30,079 slide checks during mute. |
| Host event timing | 144 CLAP renders at 44.1, 48 and 96 kHz covered all 16 Normal speed pairs. All 6,912 step hits, 13,722 lock writes and 12,960 messages fell within one sample of the expected host grid, including the two-sample lead. |
| Standard six-track comparison, including POLY | All 25,344,000 output words matched. |

**Bitwig Studio 6.2 Beta 3 on macOS.** A temporary CLAP note effect sent
five cycles of a note, release, CC, pattern load, kit dump and kit request
on one track. A silent test build using Super's processing code received
all five notes, releases and CCs. Bitwig accepted all 15 SysEx events from
the sender and delivered none to the receiver. Direct CLAP delivery loaded
the pattern and kit and returned the requested kit. This tests that device
chain only. The external MIDI input path remains unverified.

**What changed in old files.** Super 0.32.0 rewrote 74 patterns in the file
test. Of these, 73 had chord data such as unused entries, unmatched mask
bits and extra notes. One had unused lock-count data with no occupied slots.
The new comparison includes single and bulk file export, direct CLAP SysEx
and project recall.

**Empty lock rows.** A SysEx file can reserve a slot with all 64 values
empty. The OS treats that page as occupied when a slide crosses into the
pattern. None of the 4,331 occupied rows in the files tested were empty.
With these rows added in generated patterns, all 58,907 slide checks
matched, including 14,712 during mute.

### 0.32.0

The audio comparisons use Normal mode and OS 1.32B. The two emulated DSPs
receive Super's block words and the same audio at the measured input positions.
The tests skip the power-on ramp and use Super's assignment timing and open FX
envelope on both sides. They leave the DSPs' working memory intact. Separate
checks run the main processor, including tests with both DSPs connected to it.
Extended Ranges has no hardware reference.

| Comparison | Coverage | Result |
|---|---|---|
| Six tracks through the CLAP code, random controls, notes, routing, LFOs, SRR and tempo, including POLY | 264,000 blocks, 25,344,000 output words | All matched |
| Three older runs previously listed here as unresolved | 90,000 blocks, 8,640,000 output words | All matched |
| Rapid SRR changes with large tempo drops, both DSPs | 72,000 blocks, 12,816,000 output and state words, 6,912,000 delay writes and 77,328,000 working words | All matched |
| Long DTIM and falling tempo through CLAP, with SRR at zero | 60,000 blocks, 5,760,000 output words | All matched |
| SRR dropping to zero after a negative fractional position, all 22 machines | 16 runs, 4,096 blocks | All matched |
| Repeated forced SRR drops on all three tracks of each DSP, phase reset every 64 blocks | 16 runs, 65,536 blocks | 9 runs matched, 7 reached program memory |
| LFO slide targets through the main processor's control loop | 75,000 updates with 120,763 targets | All matched |
| Slide setup and interpolation through the main processor's clock routine | 10,000 steps, 10,768 slides, 279,541 clock steps | All matched |
| MULTI ENV settings including PORT on kit load and export | 4,800 kits, 57,600 track loads | All matched |
| Six RINGMODs with EXT at the positions above | 108,000 input taps, 1,728,000 output words | All matched |
| Random machine changes, SRR at zero | 479 changes, 4,608,000 output words | All matched |
| Random changes with a simultaneous note, averaging 1,377 blocks between changes | 951 changes, 122,880,000 output words | All matched |
| All 462 directed changes on each track, both with and without a note, holding for 12, 24, 270 or 1,377 blocks | 8 runs, 44,336 changes, 312,814,080 output words | 7 runs matched, 1 differed |
| Rapid random changes, including SRR, EXT and tempo changes | 72 runs, 221,996 changes, 142,848,000 output words | 36 runs matched, 36 differed |

**Timing on the whole emulated instrument.** The stereo buses and track 3's
audio arrived two blocks later on the other DSP. The three mono signals
arrived one block later. All 1,124 blocks checked across NORMAL, AB=MIX and
6xMONO followed those transfer times. The control loop ran once per two DSP
blocks. All 95 LFO steps measured across three loads used 16 elapsed blocks.

All 42 common transpose changes reached tracks 3 and 4 one block after the
others. The second MULTI ENV command also followed the first by one block
in all 384 note-on and release tests. The six notes themselves followed
the regular schedule in 298 of those tests. The processor can send part
of a chord before it finishes handling the other notes.

The PRCH trace followed pitch from the source DSP through the main processor
to the other DSP. The fixed schedule reproduced 37,797 of 38,226 pitch words
across 23 runs, compared with 9,156 for the old one-block delay. Interrupts
can hold a value longer or skip a transfer. For the input, 8,106 blocks
across 42 kits gave the INP positions above. EXT latches its position on
assignment. The most frequent offsets are used here. Tracks 2 and 3 also
showed +13 and +2 respectively.

**SRR and extreme delays.** Each group of three tracks shares a working
area. After a sudden change, SRR or the delay can read a sample, a filter
product or a fractional word left by an earlier stage or another track.
Super now keeps those intermediate values. The stress tests include delay
rates below half speed and a sequence of SRR values 87, 26, 28 and 0
that can take the read position past the end of the normal list.

**Program memory.** After a switch, a sample left by the old machine can
become an index into a new oscillator's coefficient table. Super follows
these reads into native curves, sample data, live effects, bus buffers and
oscillator and filter state. It returns zero for unmapped locations. On the
unit an index can reach executable instructions. An extreme SRR position
can do the same. Super contains no firmware program, so these cases can
sound different and a difference can persist through later switches.

The ordered test that differed was the 1,377-block run without simultaneous
notes. It first differed on FLANGER → SAW on track 4. All 58 out-of-range
reads recorded across the ordered and rapid random change tests landed
in instructions. In a separate diagnostic, making the emulated DSP read
zero there made every one of those runs match. The table reports the
original results. The seven forced SRR failures also traced to instructions.

### Earlier checks

| What | Checked against | Amount | Result |
|---|---|---|---|
| Three tracks on one DSP, any machines, with NEIBOR, the inputs, bus sums, inserts, AB=MIX and 6xMONO, from random block words | each of the firmware's two kernels in a DSP56300 emulator, with its own track loop and mix | 1.2 M blocks, 211 M words | 0 differ¹ |
| The second pitch glide (the sequencer's transpose, block word 34, at the speed of word 28), in the same three-track runs with both words at random | the same | 12 runs, 300,000 blocks | 0 differ¹ |
| MULTI ENV: its level and stage, and the three tracks under it, with its four knobs and commands at random | the same | 800,000 blocks, 142 M words | 0 differ¹ |
| The plug-in's own code: six tracks with random knobs, LFOs, notes on the tracks' and MULTI TRIG's channels, MULTI ENV, TRIG POS, bends, tempo, routing and input | both kernels, joined as below | 12 runs, 240,000 blocks, 23 M words | 11 matched¹ and one had the delay difference fixed in 0.30.2² |
| The same in POLY: one instrument's six voices on the six tracks | the same | 6 runs, 120,000 blocks, 11.5 M words | 0 differ¹ |
| The same (not POLY) since 0.14.1, with the first DSP's aux buffer (track 3) passed to the second as the unit's DMA does, on runs with an effect on track 4 (the rows above ran before, without it) | the same | 10 runs, 278,000 blocks, 26.7 M words | 9 matched¹ and one had the same delay difference² |
| The same handler with the tracks' own note-on and release running, tracks muted and opened through the OS's setter, TRANSPOSE's settings changing at random, steps' pitches sent alone, and the arpeggiators (their settings through the OS's setter, keys and the sequencer's notes into their lists, their clock at random): the messages, each arpeggiator's whole state and RND's words, the lists of held keys, the trig each track is left with, the mute states, what moves each track's notes | the main OS's handler, voice routines, mute setter and transpose routines | 16 runs, 240,000 events | 0 differ (a few AUTO TRACK note 127 events set aside, now covered by the release safeguards) |
| Where a note goes: every note-on and release the handler hands to the tracks, in order, and its counts and marks, with notes from MIDI and from the sequencer, MULTI MODE, the split, TRIG POS and the track shown changing at random | the main OS's note handler, TRIG POS setter and MULTI TRIG routines in a 68020 emulator | 180,000 events, 277,000 note-ons and releases | 0 differ |
| A track's held keys and KIT > TRIG: what each note-on and release writes (trigs, pitch, velocity, KIT ASSIGN's KEY and VEL), the lists and PORTAMENTO's flag, on six tracks at random, notes 0 and 127 among them | the main OS's own note-on, release and setters in a 68020 emulator | 12 runs, 180,000 events | 0 differ |
| PORTAMENTO's flag through the frames: every word of the track's block, with locks on PORT and LFOs and KIT ASSIGN rows aimed at it | the main OS's frame code (its two lines that clear PORT, the undo, the adding, the slew) | 8 runs, 400,000 frames | 0 differ |
| KIT ASSIGN's twelve rows with the stick moving, rows of all six sources edited and MIRR switched: every word of the track's block | the main OS's stick routines, row and MIRR setters, and its frame code | 8 runs, 400,000 frames | 0 differ |
| Swing: when each track's step runs, with the amount, six swing masks, tempo, speed and length at random | the main OS's clock routine on its own timer | 30 runs of 70 steps on six tracks | 0 differ (to a clock's rounding) |
| Slide: what the lock routine sets up for each locked parameter of a step (the increment, the start, the clocks), with slide and swing tracks, amount, length and speed at random, and the clock routine's stepping of it | the main OS's lock routine, and the clock routine's slide loop run in place | 12 runs, 48,000 steps, 54,740 slides set up, 1.34 M clock steps | 0 differ |
| A kit's SysEx dump: random kit memory (runs, bytes of 0x80 and more, plain kits) packed, framed and summed, then unpacked | the main OS's own sender, and its receiver taking the plug-in's message | 12 runs, 4,800 kits each way | 0 differ |
| What a kit means: each track's machine, the 56 knobs, level, routing word (outputs, key tracking, input), KIT > TRIG, TRIG POS, MULTI MODE and the split, MULTI ENV, the KIT ASSIGN rows and MIRR, after a load; and again after parameters were moved at random, saved and dumped | the main OS loading the same kit (its kit load and each track's reload), then loading the plug-in's dump | 12 runs, 57,600 track loads each way | 0 differ |
| A pattern's SysEx dump in: random patterns (trigs, pitches, chords, locks with the MIDI page's among them, swing and slide tracks, arpeggiators, TRANSPOSE, length, speed, kit) written into the OS's pattern memory in the layout its lock, step, clock and note routines read, with random bytes in the MIDI tracks' part; taken, compared field by field, asked back, and given to the OS again | the main OS's own pattern sender and receiver | 12 runs, 1,800 patterns | 0 differ; the bytes asked back are the OS's |
| A pattern's dump out, from patterns set in the plug-in (some with more than 62 locked parameters), and a pattern never touched | the OS's receiver, its memory against the same pattern written over a pattern its own clear made, and its own lock slot routine finding every locked parameter's values | 12 runs, 1,800 patterns | 0 differ |
| All 484 ordered machine pairs, including 22 same-machine selections, with and without a note at the switch, at default and randomized SYN settings | both kernels of OS 1.32B | 8 runs, 31,104 blocks, 5,536,512 words | 0 differ |
| The same pairs in continuous playback with randomized SYN settings and 12 or 48 blocks per machine | both kernels | 8 runs, 77,760 blocks, 13,841,280 words | 0 differ |
| Each track alone, and the main CPU's parts (LFOs, slew, POLY's allocator, locks, the clock routine, pattern changes, page copy, recording, a step's notes, KIT ASSIGN's VEL and KEY) | the firmware and the main OS in emulators, as listed in Mono Track's README | as there | 0 differ |
| VO-6: the whole track from random block words, with trigs, every consonant, CLEN and V-SW moving, dense and sparse | the firmware in the emulator | 800,000 blocks, 25.6 M samples | 0 differ¹ |
| VO-6's tables as the formulas build them: the four formant gain curves and the level follower's logarithm | the firmware's tables | 6,528 entries | 0 differ |
| VO-6 as a single track of the plug-in's own code, with random knobs, LFOs, notes, bends, tempo | the firmware through the host model | 240,000 blocks, 7.7 M samples | 0 differ¹ |
| VO-6 among the six tracks, and two VO-6 tracks on one DSP | both kernels | 120,000 and 160,000 blocks | One six-track run had the delay difference² on another track. All six matched¹ on 0.30.2 |
| SID, WAVE, BBOX, DDRW, DENS and GND GND, each as a single track of the plug-in's own code, with random knobs, LFOs, notes, bends, tempo (0.15.0) | the firmware through the host model | 95,000 blocks each (GND GND 30,000) | 0 differ |
| The six tracks with those machines among them, SID and WAVE following the track before; GND GND among them | both kernels | 196,000 and 84,000 blocks | 0 differ |
| A user's DigiPRO waveform's dump, taken and sent again (0.24.0): random words and names, one dump in six damaged | the OS's receiver 0x245366 and sender 0x246a94 in a 68020 emulator | 1,600 dumps | 0 differ |
| DDRW and DENS on user waveforms (checked in Mono Extra with random words in half of the places) | the firmware in the emulator | 150,000 blocks, in Mono Extra | 0 differ |
| Long DTIM and a tempo drop on all six tracks in Normal (0.30.2 and 0.31.0), with SRR at zero and the DSP working buffers untouched | both kernels | 10 runs per version, 60,000 blocks, 5,760,000 output words | 0 differ |
| Regression hashes (`tests/test_core.c`) | hashes from the firmware | every machine, all 484 ordered pairs with and without a note, delay glides, tempo drops and shared SRR working memory | pass |

¹ These earlier comparisons cleared the scratch words SRR could read after
a knob drop. The 0.32.0 comparisons above keep them intact.

² **Long delays during tempo drops.** On OS 1.32B a nearly full delay line can wrap so that the read head
is only a few samples ahead of the write head. As the line slows, the DSP can read part of the block it is
still writing. Since 0.30.2 Super follows the order of those writes, including the first word left by the
interpolator. Both saved cases now match, as do the two six-track runs that exposed them (50,000 blocks,
4,800,000 output words¹). **A sudden tempo drop can produce sustained loud noise
even with DSND at 64 and silent input.** At DTIM 87 going from 222 to 100 BPM with DFB at zero, the delay
output still peaked at −2.3 dBFS in the sixth second in both the core and the emulator. Keep monitoring
levels low when testing abrupt tempo drops with long delays.

**Machine changes on running tracks.** The unit reuses memory between machines. An oscillator can inherit
a step from a previous effect, and a delay line can still hold samples from an earlier machine. Super now
keeps those values until a machine overwrites them. While a mono machine plays, the right channel's two
smoothing filters and DC blockers keep running on the buffer shared by three tracks. This matters when
the track goes stereo again. The PHASER → SIN and SIN → THRU replays that failed on 0.30.2 now match
all 712,000 words.

The pair tests kept SRR at zero and left the DSP working buffers intact.
They ran three tracks together for 12 blocks before and 12 after each selection.
The continuous tests kept the track histories between pairs.

### Verification limits

- **Hardware and files.** The original device and transfer history of each
  archived file are unknown. No live hardware transfer or analog measurement
  was made. The C6 test ran its conversion code in isolation with generated
  inputs. It did not use C6's user interface or a MIDI cable.
- **Bitwig.** The 0.32.1 in-host check used a pair of diagnostic plug-ins. The
  release bundle was tested through CLAP and offscreen AppKit. File dialog
  tests use temporary files and stand-ins for the macOS panels.
- **Kits and patterns.** The comparisons exercise the OS's selection, clock,
  note and lock routines with generated patterns and kits. They cover the
  synth tracks. The stored MIDI track trigs count when deciding whether
  a pattern is empty. Super does not play those MIDI tracks.
- **Clock and POLY.** The arpeggiator and six-track replays compare CPU
  events. The DSP replays use Super's control words and input positions.
  Separate tests cover the release safeguards described above. The OS tests
  before 0.32.3 used the unit's internal clock and linked patterns in Normal. The host
  provides Super's clock. At six tempos all 30,240 step numbers matched,
  with up to 0.19533 ms between the emulated timer and ideal host time.
  The external clock results above are separate. Song mutes remain untested.
  The host seek tests compare the same timeline split into different
  buffers. Position changes within the usual 32-sample tolerance can be
  treated as clock jitter. Announced loop turns are handled separately.
- **Joystick.** The routing tests used distinct track, AUTO TRACK and
  MULTI TRIG channels or disabled those inputs. The unit's six additional
  MIDI tracks were disabled. When AUTO TRACK overlaps an individual
  channel, Super gives AUTO TRACK priority as it does for notes.
- What Mono Track's README lists as not verified for a single track holds here too.

0.14.2 fixes a fault found with Mono Extra under the sanitizers: in POLY an arpeggiator's note above the last key
(127) wrote past a table; such a note is now dropped, as outside POLY.

0.14.3: an LFO's PAGE or MULT set to the value it has no longer makes the host read every parameter's text again (a drag
on them did at each move; in Mono Extra that stalled Bitwig's editor). Not opened in a host.

0.14.5: a step's chord plays the track's arpeggiator out of POLY too. The sequencer sent a step's chord notes only
in POLY; the unit sends them also to a track whose arpeggiator the pattern has on (its step routine 0x234062), so a
chord entered on a step is what the arpeggiator plays. Found with Mono Extra, whose MIDI out was compared with the
emulated unit's: the same notes in the same order. Not opened in a host.

0.15.0: SID 6581, DPRO WAVE, BBOX, DDRW and DENS and GND GND, the machines Mono Extra had and Mono Super lacked, with
their tables (above). A kit's track with one of them loads as that machine. Their cores are Mono Extra's, where each
was compared alone with the firmware; here the tracks were (the table below). The editor's list has 22 machines, each
with an icon. Not opened in a host.

0.15.1: four fixes Mono Extra had, each found there against the emulated unit. While a key from outside is held on a
track, its sequencer sends none of its steps' notes and trigs (the unit's clock routine). A pattern's dump carries the
count of its lock slots (+0x556), which the unit's own lock routines count by: without it a pattern sent to a unit could
lose locks at its next edit there. An arpeggiator's OJMP goes to 15 (it has four bits; a dump's value above 7 was cut).
A page filled from a lower one as a pattern grows takes the track's swing and slide steps with it. The pattern dumps
were compared with the main OS again (900 patterns, 0 differ). The page fill got its own test in 0.18.1.
Not opened in a host.

0.16.0: the editor has everything. Under the pads, the six tracks' band: each track's machine, MUTE, outputs,
input and level meter, a click bringing its editor, and the unit's ROUTING, PATTERNS, POLY and AUTO CH. Five new
windows: JOY, ARP, TRANSPOSE, TRIG and MULTI TRIG. KIT with the memory's menu, the pattern's SWING beside the lanes.
The TRIGS button no longer lies over SCALE's name (a test counts such overlaps now). The editor is 552 points tall
at its design size (432 before): a window saved at a width keeps the width. Checked off screen by the tests, and
the six tracks' sound against the firmware again (the meters read the mix, they change nothing); not opened in a
host: the look in Bitwig, the meters' cost while drawing and real key presses are untried.

0.17.0: ARP's window has the arpeggiator's rhythm and offset track, the last of the unit's settings that had no
place on the editor: steps switched by their cells, offsets drawn in a lane. The machines' list can be used in one
press: held, dragged to a machine and let go. Tested off screen (the steps through the pattern's dump, the undo
steps, the list's press); how the arpeggiator plays an offset was checked against the OS before (0.11.0), not again;
not opened in a host.

0.17.1: the other lists work by one press too, as the machines' does: the boxes' lists and the LFOs' TRIG and WAVE.
Tested off screen; not opened in a host.

In 0.17.2, arrow edits set the pitch for new trigs. Offscreen editor tests cover repeated edits, several held
steps, switching tracks and playing a new MIDI note. This change has not been tested in Bitwig or compared
with the hardware's editor.

Versions 0.18.0 and 0.18.1 offered KEEP PARAMS in the machine list. From 0.18.2 through 0.34.0, RESET SYN took its place.
In 0.34.1, the machine name takes that action and RESET TRACK resets all seven pages.

In 0.18.1, extending a linked pattern fills new pages on all six tracks. Offscreen tests cover the page buttons,
LEN drags, existing trigs and locks, swing, slide, undo grouping and PER TRACK. A separate comparison with
Mono Extra 0.20.3 covered all 23,814 combinations of starting length, ending length and selected track twice,
once with random swing steps and once with edits to the first bar of the default swing pattern. The six tracks
matched byte for byte in every case. The audio comparison with the firmware found no differences in 240,000
blocks. The editor change has not been tested in Bitwig or against the hardware.

In 0.18.2, both machine choices follow Mono Extra 0.20.4. All 5,808 comparisons matched across 22 starting
machines, 22 destinations, six tracks and both choices. These checks compared kit bytes, page values, sounding
locks and input routing. In 29 assignment cases the kit from LEVEL onward also matched saved results from
emulated OS 1.32B. Offscreen editor tests captured the plug-in state during the host's undo callback, replayed
undo and redo and compared the full saved state byte for byte. They also checked reselecting a machine, two
picks before a host flush, imported LFO values, the mouse and both Enter keys. A separate run checked all 798
parameters after each of 44 changes with a note held in a host without CLAP undo. The firmware audio check
matched for 240,000 blocks with fixed machines. The live transition limits above still apply. The new editor
and undo behavior have not been tested in Bitwig.

In 0.18.3, offscreen editor tests checked all four SCALE pages across all six tracks, including track changes
through ARP and the host's EDIT TRACK parameter. They checked that the first pad on page 2 edits step 17,
that a partial page stays visible and that visiting a shorter track preserves the page choice. Page navigation
left the saved state and undo history unchanged. The firmware audio comparison matched for 240,000 blocks
with fixed machines. The editor change has not been tested in Bitwig.

In 0.18.5, offscreen AppKit tests checked the Space latch with all 696 groups of one, two or three trig keys.
They checked all four arrows after release and verified that the next Space press and release reached the host
with those pads still selected. The firmware audio comparison matched for 240,000 blocks with fixed machines.
The keyboard tests used simulated events. Physical keyboard rollover and Bitwig's transport remain untested
with this shortcut.

In 0.19.0, offscreen AppKit tests checked the LFO captions, three badges on one dial, hover in both
directions, pin previews, held and latched trigs, playing locks and an LFO moving another's DEST.
The firmware audio comparison matched for 240,000 blocks with fixed machines and a separate
12,000-block POLY run. The new display has not been tested in Bitwig.

In 0.20.0 an offscreen AppKit test checked all three colored dots in successive frames
with a playing BASE lock, CLAP parameter modulation and three LFOs. It also checked both
limits and the return to the kit value. Core tests cover clipping between additions,
cancellation, gates and one LFO changing another's speed. The firmware comparison matched
for 240,000 blocks with fixed machines and two more runs of 12,000 blocks, one in POLY.
The host events came from the test harness. The new arcs have not been tested in Bitwig.

In 0.21.0 the offscreen AppKit test moved each of the six LV sliders and checked the track number
on the host's LEVEL gesture, the main TRK LV slider, and the unchanged AMP VOL and other levels.
It also checked fine adjustments, typed dB values, reset, host modulation, trackpad momentum between
strips, mixing with ARP open and closing mid-drag. The firmware comparison matched for 240,000 blocks
with fixed machines and two 12,000-block runs, one in POLY. The sliders have not been tried in Bitwig.

0.21.1 applies host modulation of TRK LV, including the LV sliders, in the next control frame
(48 samples in that version, 32 since 0.32.0).
Earlier it went through the unit's knob smoothing and took about 30 ms. The stored level still
moves at the unit's knob speed. Every other modulatable parameter already worked this way.
clap_test checks that a -127 offset silences the track and that 0 restores it; 0.21.0 fails it.
It has not been tried in Bitwig.

0.22.0 paints the lanes over the pads as FL Studio's step sequencer does, in both lane sets: a drag paints or
clears every cell it crosses on its lane, a right drag clears, and each press is one undo step. The offscreen
AppKit test drags on AMP, FILT and LFO and on the slide and swing tracks: a fast drag that skips cells, drags past
both ends and across the gap between the two halves, a pointer wandering over the other lanes, a right drag from
an empty cell, ctrl, the missing third lane and the undo count. Nine planted bugs each failed it. The events came
from the test, not from a mouse, and the lanes have not been tried in Bitwig. Only the editor changed, so the
firmware comparison was not run again.

0.23.0 adds the unit's copy and clear between tracks: SUPER COPY's TRACK, MELODY and MACHINE from a right-click on
a track's cell, CLR (CLEAR PATTERN) in the pattern grid and Clear Kit… in KIT's menu. The rules are Mono Extra's,
whose copy, paste and clear were compared there with emulated OS 1.32B's memory; Super's port of them was not
compared with the unit itself. The offscreen AppKit test pastes and clears each of the three between tracks and
reads the result back from the pattern's dump, the parameters and the locks, with CLR at ALL TRACKS and PER TRACK,
Clear Kit, and the undo steps. Five planted bugs each failed it. The menu was opened by the test, not a mouse, and
none of this has been tried in Bitwig. Neither the DSP nor the main CPU's model changed.

0.24.0 takes the user's DigiPRO waveforms, as Mono Extra does: from a `.syx` file or over MIDI, named on DDRW's and
DENS's wave knobs, played, saved with the project, sent back on request and from the menu, erased. The dump's code is
Mono Extra's; Super's copy was compared again with the OS's receiver and sender (1,600 dumps, 0 differ; a planted
checksum bug: 35 of 40 differ). `tests/super_test.c` sends a waveform over MIDI and checks its name, its sound against
the factory's, the answer to a request, a damaged dump refused, the state (version 14 with it, 13 without, the waveform
carried to another instance and played there) and a cut state refused; the offscreen AppKit test imports a file, reads
the knob, both menus' items, the export and the erase with their undo steps. Six planted bugs each failed one test or
both. No real user waveform or C6 file was at hand, and nothing of it has been tried in Bitwig. The DSP did not change.

0.25.0 added INTL to all three LFO tabs. In 0.25.1 the gated waveform scrolls in place of
the dot. The gate and countdown used for the display matched emulated OS 1.32B across 50,000
control frames. Offscreen AppKit tests check the moving cuts, dense pulses, stopped and fast
waves, the 4 Hz transition, host modulation and separate HOLD traces in POLY.

0.25.3 keeps the HALF marker correction from 0.25.2 and restores the original ramp outline.
The offscreen test checks the outline, both endpoints, a fast ramp and the return to zero
in ONE. The LFO model matched emulated OS 1.32B across
6,144 control frames with INTL off and on. Audio matched all 25,344,000 output words in
264,000 blocks, including 12,000 in POLY. The drawing was checked offscreen only.

0.26.0 adds [precise values](#precise-values) on the newer machines, the track strips and setup controls.
The readout tests measure the oscillator phases, sync and retrigger
counters, vowel filter coefficients, sample offsets, fade steps, detuning
and envelope gains in the native cores. The CLAP tests check formatting,
typed values and changes to related parameters. The editor tests check
all 21 machines with SYN controls. GND GND has none. The audio comparison
with emulated OS 1.32B matched all 25,344,000 output words in 264,000
blocks. The displays were checked offscreen in AppKit. These units are
calculated by the plug-in. They have not been measured on a physical unit.

0.34.1 adds two-stop ON/OFF dials, a dedicated menu button and the
[keyboard capture shortcut](#keyboard-capture). The machine name keeps
the other pages. RESET TRACK resets them.

0.34.0 adds [selective SysEx import](#import-a-selection), editable kit
links in PATTERN and a [compatibility review](#export-and-compatibility)
before writing kit, pattern and bulk files.

0.33.0 adds the [DigiPRO Manager](#digipro-manager) for previewing and
editing individual waveforms without changing the saved project format.

0.32.3 clears stale PRCH pitch on host reset and keeps raw MIDI system
messages from applying POLY or kit changes early. See [Accuracy](#accuracy)
for the external sync, swing, pitch transfer and RINGMOD checks.

0.32.2 loads linked kits before the first step. Held synth voices take
their new sound on the next note or AMP trig. It also fixes lost releases
on AUTO TRACK and overlapping pitches, follows timed transport changes
and keeps keyboard arpeggios running across seeks and stops. See
[Accuracy](#accuracy) for the joystick checks and remaining differences.

0.32.1 keeps imported chord lists, corrects the ARP clock at a pattern
change and keeps all six linked playheads together through POLY. It also
preserves held voices on source changes and POLY off. Kits with different
LEGATO and PORTAMENTO modes on each track, muted steps and swung changes
of speed can sound different. See [Accuracy](#accuracy) for the file and
Bitwig checks and the remaining limits.

0.32.0 follows the timing measured with both DSPs and the main processor running
together. It changes LFO slides and INTL, pitch transfer, audio inputs, RINGMOD EXT
and the [reported latency](#how-it-behaves). It keeps the two MULTI ENV settings
of imported kits, exact LFO list locks and more of the working memory used by SRR,
delay and machine changes. The 1,596 automation IDs are unchanged. See
[Accuracy](#accuracy) for the remaining timing and program-memory differences.

0.31.0 preserves shared machine memory and continues the right filter during mono playback.
Projects with machine changes can sound different. Controls, automation IDs and the project
format are unchanged. In Normal, 33,252 live changes in six CLAP runs matched emulated
OS 1.32B. Both runs at 270 blocks per machine and one randomized run exposed
[remaining differences](#accuracy). The standard
six-track comparison including POLY matched all 25,344,000 words¹. I have not tried this
build in Bitwig or on a physical Monomachine.

0.30.2 fixes the two known [track delay differences](#accuracy) in Normal mode.
As on the emulated DSP, a sudden tempo drop with a long delay can produce
sustained loud noise even with the send closed.
The standard six-track comparison, including POLY, matched all 25,344,000 output
words in 264,000 blocks against emulated OS 1.32B¹. The Extended Ranges delay
matched 0.30.1 byte for byte over 100,000 blocks. Controls, automation and saved
projects are unchanged. I have not tried this build in Bitwig or on a physical
Monomachine.

0.30.1 adds regression tests for the KIT menu and the six stereo track meters.
The tests drive the editor offscreen, answer its kit prompts and compare the drawn
bars with the plug-in's audio output. There are no changes to controls, DSP,
automation or saved projects. In Normal, all 25,344,000 output words in 264,000
blocks matched the emulated DSPs, including 12,000 blocks in POLY. I have not
tried this build in Bitwig or compared it with a physical Monomachine.

0.30.0 adds older pattern import and bulk SysEx export. The conversion matched
emulated OS 1.32B on 96,000 generated patterns across versions 2–5. For version 3,
the comparison initialized unused chord scratch space to empty. On hardware those
unused bytes can depend on previous contents. The emulated OS received and sent
back both test files byte for byte, one with all 256 dumps and one with five
patterns and three kits. Offscreen AppKit tests used the real menu commands and
range controls with a stand-in for the system save panel. A full export matched
after import, project recall and re-export. In Normal, 25,344,000 output words
in 264,000 blocks matched the emulated DSPs, including POLY. The DSP, parameter
IDs and project format are unchanged. I have not tried this version in Bitwig
or transferred the files to a physical Monomachine.

0.29.4 adds the shared POLY row and six voice displays. Offscreen AppKit tests
send notes through the plug-in, check voice assignment, stealing, release, transpose
and stereo meters, and exercise the shared controls and track switches. I checked
50%, 100%, 150% and 200% with precise values shown and hidden. With POLY off,
the idle track band matched 0.29.3 pixel for pixel at all eight settings. The DSP,
voice allocator, parameters and state format are unchanged. In Normal, 25,344,000
output words in 264,000 blocks matched emulated OS 1.32B, including 12,000 blocks
in POLY. I have not tried this build in Bitwig.

0.29.3 adds the ARP playhead, scrolling and typed offsets. Offscreen AppKit tests
drive the arpeggiator through rests, a short loop and all 64 steps, including page
and track changes. They check the drawn marker, SID, a held key with the transport
stopped, simulated wheel and trackpad gestures, undo and state recall during edits.
I checked the editor at 50%, 100%, 150% and 200% with precise values shown and hidden.
The DSP and state format are unchanged. In Normal, all 25,344,000 output words
in 264,000 blocks matched emulated OS 1.32B, including POLY. I have not tried this
build in Bitwig or tested the gestures on a physical trackpad.

0.29.2 separates the number from the rest of the button for double-clicks.
I checked entry and reset on SWING and all six track TRANSPOSE buttons at
50%, 100%, 150% and 200% with precise values shown and hidden. Offscreen AppKit
tests compare regular drags, Shift drags and scrolling on PAGE, DEST and ADD in
JOY, VEL and KEY. They also check ARP's short dial ranges. The DSP and state
format are unchanged. In Normal, all 25,344,000 output words in 264,000 blocks
matched emulated OS 1.32B, including POLY. I have not tried this build in Bitwig.

0.29.1 adds text entry for setup dials and numeric boxes. Offscreen AppKit tests
cover both readout lines, typed units, invalid input, cancel, reset, held steps,
state recall and gestures on the Normal and Extended automation lanes. I checked
entry at 50%, 100%, 150% and 200% with precise values shown and hidden.
The DSP and state format are unchanged. In Normal, all 25,344,000 output words
in 264,000 blocks matched emulated OS 1.32B, including POLY. I have not tried
this build in Bitwig.

0.29.0 stores [both ranges](#extended-ranges-experimental). The CLAP tests
send automation and modulation to the inactive mode and compare the audio
sample for sample with a control instance. They also cover preset and project
recall, older projects, malformed states and all 1,596 parameter IDs.
Offscreen AppKit tests check gestures, undo, initial conversion and different
locks at the same step. A separate preset test filled all 5,505,024 lock
positions across both modes and restored them with each mode selected.
A playback test switched 35 times and checked held locks, modulation and
remote pages. At 44.1, 48 and 96 kHz, the 66 chorus-only state renders
matched 0.28.1 byte for byte. In Normal, all 25,344,000 output words in
264,000 blocks matched emulated OS 1.32B, including POLY. The experimental
ranges have no hardware reference. I have not tried this version in Bitwig.

0.28.1 matched values when switching [Extended Ranges](#extended-ranges-experimental).
Offscreen AppKit tests cover the six tracks, a sounding lock, an inactive
pattern, timing, nearest endpoints and state recall. In a separate playback
test at 44.1, 48 and 96 kHz, six switches at each of six feedback settings
held the coefficient within one 24-bit unit. Stereo impulse tests check the
first tap and the polarity of two repeats. With low-level noise, minimum DEL,
zero DEP and fully wet MIX, +99% feedback measured about 46 dB louder than
in 0.28.0, within 0.7 dB of −99% on each channel at those rates. The effect
depends on the input and settings. The 66 chorus-only version 15 renders
matched 0.28.0 byte for byte. With the switch off, all 25,344,000 output
words matched emulated OS 1.32B across 264,000 blocks, including POLY.
The extended sound has no hardware reference. I have not tried this build
in Bitwig.

0.28.0 expands the same [Extended Ranges switch](#extended-ranges-experimental).
With it off, all 25,344,000 output words matched emulated OS 1.32B across
264,000 blocks, including POLY. The experimental mode has no hardware
reference. Its core tests exercise all 22 machines at extreme settings and
switch back during playback. They measure three delay taps, the longest
delay at 30, 120 and 300 BPM, frozen reverb lines and the final BBOX start
position on all 24 drums. A separate timing check covered 672 swing schedules
at six speeds. At 44.1, 48 and 96 kHz, locks, LFOs, host modulation and
automation each drove DFB and chorus FB through zero. At those same rates,
loading chorus-only version 15 states for all 22 machine choices gave
byte-identical audio in 0.27.0 and 0.28.0 across 66 renders, including
the silent GND machine. CLAP and offscreen editor tests cover typed values,
version 16, filter tracking, slow playback, bend presets and edits on
the fourth page of the arpeggiator. These tests do not establish the sound
quality of every combination. I have not tried this version in Bitwig.

0.27.0 adds [Extended Ranges](#extended-ranges-experimental). With the switch off,
all 25,344,000 output words matched emulated OS 1.32B across 264,000 blocks.
Bipolar chorus feedback goes beyond the hardware. Its tests check the coefficient
at 1,271 positions and the polarity and level of stereo impulse repeats at seven
settings, including silence after the first wet tap at zero. In a separate
instrumented run at 44.1, 48 and 96 kHz, locks, LFOs, host parameter values and
host modulation each drove the feedback through zero. CLAP tests check audio,
typing, defaults, state with and without user waves, and isolation between
instances. Offscreen AppKit tests check the menu, undo, redo and double-click
defaults. The checks did not include a live Bitwig session.

0.14.4: the arpeggiator in POLY. A key went past it there and sounded as one held note; the note handler's POLY branches
are the OS's now: an arpeggiator takes the keys and the sequencer's notes first, and the poly track's own plays into the
voice allocator. A note sent on by AUTO TRACK or MULTI TRIG reaches the allocator whatever its track, as on the unit.
Checked against the OS's handler in POLY on each of the six tracks (90,000 events, what goes to the allocator and the
arpeggiators' whole state: 0 differ) and outside POLY (45,000 events, 0 differ). Not opened in a host. Not ported from
Mono Extra 0.10.1: the unit's rule that a track's sequencer is silent while a key is held on it.

## Build

Use CMake 3.20 or newer. The repository includes the CLAP and VST3 C
headers. A plug-in build needs neither a separate SDK download nor an
installed copy of the other format.

- **macOS** uses Apple Clang and AppKit from Xcode or Command Line Tools.
  The default is universal, targeting macOS 11. The build signs both
  bundles ad hoc. The older `./build_macos.sh` still builds just the CLAP
  bundle at `build/Mono Super.clap`.
- **Linux x86_64** uses GCC or Clang. For example, on Ubuntu install
  `build-essential cmake ninja-build pkg-config libx11-dev libcairo2-dev libsystemd-dev`.
  For headless tests add `xvfb xauth fonts-dejavu-core dbus-daemon`.
- **Windows x64** uses the MSYS2 UCRT64 shell. Install
  `mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja`
  with pacman. Run the configure command with `-G Ninja`.

```sh
cmake -S . -B build/ci -DCMAKE_BUILD_TYPE=Release
cmake --build build/ci --parallel
```

Use `build/ci/plugins/Mono Super.clap` and `build/ci/plugins/Mono Super.vst3`.

### Optional Windows diagnostics

Configure a separate build directory with `-DMONO_DIAGNOSTICS=ON` to
build **Mono Super Test**. This Windows-only instrument has its own IDs
and preferences. Use it in a temporary project. Normal builds omit the
logger. Opening the test editor starts a local log. Play the same passage
with the editor open and closed, then reopen it. The top-left display
menu's **Show Diagnostic Log Folder...** opens the containing folder.

The file is `%LOCALAPPDATA%\Mono Super Test\Mono Super Test.log`, with
`%TEMP%` as a fallback. It records processing times as a fraction of each
buffer's duration, display and draw timings, focus and input counts.
The log counts shortcut presses, repeats, releases, silent typing keys
and unlabelled releases separately. It also counts track switches,
other control refreshes, focus losses during those changes and redraws.
Each session starts with the build number and a DAW category (`Live`,
`FL-Studio`, `Reason` or `other`). The full host name is discarded.
Audio processing puts timing records in a bounded queue. The main thread
writes the file. The file stops growing at about 8 MiB. Close the test
instance and move the file to start fresh. The plug-in records no audio,
note values, key names, typed text, project contents or file paths.
It sends nothing automatically.

## Tests

```sh
ctest --test-dir build/ci --output-on-failure
```

The editor test uses a real display. On headless Linux prefix the command
with `xvfb-run -a -s '-screen 0 3200x1400x24 -noreset'`. For AddressSanitizer and
UBSan on macOS or Linux, configure a separate build with `-DMONO_SANITIZE=ON`.

- `tests/vst3_test.c` loads both formats, checks the VST3 factory,
  interfaces, parameters, state and audio against CLAP.
- `tests/resampler_test.c` compares the resampler with the full interpolation
  window in both directions at twelve rates. `win_display_test --raster`
  checks native keyboard capture, wheel behavior and partial redraws
  without a composition device.
  A Windows diagnostic build adds `win_log_test` for the two modules,
  including logging across editor close and reopen and checks on file content.
- `tests/editor_test.c` embeds both native editors, checks changes and
  gestures through the host, resizes and reattaches the views and checks
  VST3 callbacks without an open window. Windows checks include
  host-forwarded keys, repeats, unlabelled releases and focus changes.
  The release workflow sets `MONO_TEST_DIALOGS=1` on isolated Windows and
  Linux test desktops. This runs the SysEx and DigiPRO file tests in a
  temporary folder. Windows drives the owned system dialogs. Linux uses
  a private `dbus-run-session` with a test FileChooser service.
- `tests/win_display_test.c` reads back physical pixels at 125%, checks
  rounding at 96 through 288 DPI and returns the view to the native display.
- The [GitHub Actions workflow](.github/workflows/release.yml) builds and
  exercises the plug-ins on each system. It packs six ZIPs, checks each
  architecture, loads the extracted binaries and verifies the combined
  archive list. It runs clap-validator, Steinberg's VST3 validator and
  Tracktion's pluginval at strictness level 10. Only a matching
  version tag at the tip of `main` can publish. The release job compares
  downloads to the build's checksums before publishing.
- On macOS, `sh tests/check.sh "build/ci/plugins/Mono Super.clap"` adds
  the AppKit suite, Intel runs via Rosetta, sanitizer builds and, when
  installed, `clap-trap` at 44.1, 48 and 96 kHz plus its state check.

- `tests/test_core.c` needs no firmware: tables (VO-6's too) and every machine's track against hashes taken from the firmware,
  the values' formulas measured on the machines, and MULTI ENV, the note handler and KIT > TRIG against hashes of
  their own, taken when they matched the firmware and the main OS; a kit's SysEx dump against the hash of the
  message the unit's own sender makes of the same memory, and a cleared pattern's against the unit's dump of a
  pattern it cleared. It also checks the conversion of 256 generated older patterns against the OS's result.
  Four bus hashes cover every pair of machines in isolation and in continuous playback, with and
  without a note at the switch. Further checks cover shared memory after SRR drops and tempo
  changes, inherited coefficients, the two pitch transfers, input offsets and LFO slide timing.
- `tests/super_test.c` loads Mono Super from the bundle: its parameters, which track a note's channel and a
  parameter reach, the outputs, NEIBOR, the input, MACHINE and what an assign resets, MULTI TRIG's two modes,
  MULTI ENV, TRIG POS and its chain, a key let go under another, the LEGATO trigs, PORTAMENTO in both settings,
  one pattern for all six and PER TRACK, TRANSPOSE (the track's, the pattern's, FIX, MAJ, MIN, a change under a
  held key, each pattern its own, POLY), the joystick (the bend's range both ways, the controllers, a row aimed
  elsewhere, the channels), swing (a swung step's place at 80%, the next step's, 50%), slide (VOL rising between two locks, through a
  step that does not lock it, to the same end), the arpeggiators (KEY with UP, RNGE, the stop, SID, the trig
  switches, the rate, each pattern its own, a rhythm track from a state), the mutes (the envelope's release, MULTI TRIG, a muted track's
  pattern), POLY, a machine change while it sounds, its state (the older versions' too: 0.1.0's loads with MULTI
  TRIG off, as it played, 0.3.0's with PORTAMENTO ALWAYS and the LEGATO trigs on, 0.4.0's with no track muted,
  0.5.0's with each track's patterns its own, 0.6.0's with no transpose, 0.7.1's with the controllers moving
  nothing, 0.8.0's with no swing, 0.9.0's, 0.10.0's with no arpeggiator, 0.11.1's with no kit in the memory), the
  kit memory and SysEx (a kit in and out byte for byte, LOAD KIT into the parameters with the host told, a
  DigiPRO track empty and back out as it came, SAVE KIT writing only what moved, wrong checksums, lengths and
  versions refused, the memory in the state), a pattern's SysEx (a cleared pattern, one made by hand in and out
  byte for byte with its MIDI track's part, played with its lock, its settings in the parameters, its kit brought
  when it begins and not otherwise, conversions from versions 2–5, unsupported versions and bad checksums
  refused, the patterns' kits and images in the
  state, 0.12.0's state with none). It also measures impulse timing through both DSPs and 6xMONO, and checks
  notes and automation across control boundaries and resets at 44.1, 48 and 96 kHz with different host buffers.
  Further tests run linked kits without a host callback, change a kit during
  a slide, compare joystick routing by sound and release repeated notes across
  edits to transpose and routing. They exercise timed seeks, a stop during
  a mixed arpeggio, tempo ramps and loops shorter than one MIDI clock.
  The timing tests compare swung steps with individually timed MIDI notes,
  add a second clock to a running and stopped host, and check SID and WAVE
  pitch transfers across a reset. RINGMOD's EXT input is checked on all
  six tracks at startup and after assigning the machine at each of the 32
  samples in a control frame. Other checks cover a split MULTI ENV kit and
  the sound of slides between imported LFO list values.
- The editor tests cover the separate MULTI ENV readout, changing one shared field and
  copying locks without losing their original list values.
- The "capture" and "switches" parts in `tests/editor_gui.h` check keyboard
  focus, MIDI pitch memory, two-position dials, automation and recorded locks.
- The "kit" part of `tests/gui_test.m` clicks KIT and selects the menu commands. It drives the kit grid
  for Save Kit As, Load Kit and Clear Kit, checks slots 1 and 128, and undoes a clear. It exercises
  SysEx import, single kit and pattern export, and user waveform export and erase. It checks cancellation,
  undo history and editor refreshes without opening modal windows.
- The "waves" part opens DigiPRO Manager from both menus. It checks the preview and offline silence,
  name entry, file drops, damaged dumps, duplicate entries in a bank, drag and keyboard moves,
  single-slot export and erase, undo, and the DDRW and DENS labels in both ranges.
- The "meters" part plays notes on each track separately and on all six together at 44.1 kHz.
  It measures left and right peaks at output AB and checks the corresponding bars with precise values
  shown and hidden. It also checks silent tracks, peaks between refreshes, the 24 dB/s fall and the
  return to silence.
- The "bulk" part of `tests/gui_test.m` covers both menus, cancellation, ranges across banks, linked kits,
  empty slots, undo and a full file round trip through project state.
- The "library", "links" and "compatibility" parts in `tests/sysex_gui.h`
  exercise the import table, range placement, conflicts, pattern preview,
  kit assignment and playback, copy across modes, and the warnings at
  and beyond the file limits. They compare exported bytes with the review
  and check that cancelling, a failed write or a project recall during
  review leaves the stored kits alone.
- `tests/gui_test.m`'s part "super" also takes the kit being played from the editor as a dump, changes it and gives
  it back: it is played, as undo steps, and the editor is made anew only after the call. The same with the pattern
  playing, which the editor then shows. The lanes as the slide and swing tracks (a cell, a drag and a right drag, the third
  lane, a name, what is drawn), the grid's CPY and PST with another track's trigs and the pattern's tracks, and a kit saved and
  loaded by number.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's: they check a single track and its editor. The
  bundle lists Mono Super alone; the tests reach the single tracks through a factory of their own
  (`works.reconstruction.monosuper.tracks`), which no host asks for.

## License

GPL-3.0-only. See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY.md)
for the CLAP and VST3 header licenses and trademarks. This is an independent
project with no affiliation with Elektron or Steinberg.
