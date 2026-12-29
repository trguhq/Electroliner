// The page's music before a run: three tunes, played by a small dance band made here, heard as from a phonograph.
//  - 'title', the title screen's: "Chicago (That Toddling Town)", words and music by Fred Fisher, published in 1922 by
//    Fred Fisher Inc., New York: in the public domain (docs/DATA.md, "The title screen's music", has the sources). The
//    tune, its harmony and its words are transcribed below from the 1922 print and from nothing later; the arrangement
//    for a small dance band is made here, and so is the singer.
//  - 'daisy', the title screen's other song, once its version has been clicked: "Daisy Bell" of 1892, sung by a man and then
//    by a man and a woman. It is in web/daisy_music.js.
//  - 'menu', the chooser's and the panels': "It Had to Be You" of 1924, played and not sung. It is in web/menu_music.js,
//    which hands it to this file's player with titleMusic.tune(), as the other does.
// Nothing is a recording. All go through web/phonograph.js, which makes of them the sound of a 78 rpm record.
//
// How the page uses it (web/electroliner.js, titleTune, is where all of it is asked):
//   titleMusic.play('title');  // or 'daisy' or 'menu': the tune wanted now. First in the handler of the first touch, click or key
//                              // (a browser allows no sound before one), then whenever the screen in sight changes, and
//                              // when the page's sound is switched back on. With nothing playing it makes or resumes
//                              // the page's one AudioContext through ElSound.start(), sets the needle down and plays:
//                              // from the top the first time, afterwards from the start of the bar at which that tune
//                              // was last left. With the other tune playing, that one fades out and this one in, over
//                              // 1.5 s; a tune asked for again while it is still fading out comes back up from where
//                              // it is. It does nothing if that tune is playing already, and nothing at all while the
//                              // sound is switched off (ElSound.isOn() false).
//   titleMusic.stop(1.5);      // when a run's loading begins; titleMusic.stop(0.3) when the sound is switched off (also
//                              // titleMusic.play(null, seconds)). Fades over that many seconds, the record's surface
//                              // with the music, then stops and disconnects every node it made.
//   titleMusic.playing         // true between a play that began the music and the next stop, whichever tune it is
//   titleMusic.now             // the tune wanted now ('title', 'daisy', 'menu'), or null
//   titleMusic.start()         // as it was before there were two: play('title')
// It needs web/sound.js, web/music.js and web/phonograph.js loaded, and neither the simulator nor a run. Its sound goes
// in at ElSound.music, which the sound switch (ElSound.toggle, the Q key's) shuts whether or not the simulator is there.
'use strict';
window.titleMusic = (() => {
  const BPM = 176, BEAT = 60 / BPM;        // a fox-trot in two: 88 half notes a minute (ASSUMED: the print says "Moderato")
  const SWING = 0.55;                      // where in its beat an off-beat eighth falls: a slight lilt (ASSUMED)
  const TQ = 6, BAR = 4 * TQ;              // ticks: six to a quarter note, so an eighth is 3 and an eighth of a triplet 2
  const LEVEL = 0.15;                      // the whole of it, into the engine's music input (the levels: docs/DATA.md)
  const AHEAD = 0.45, EVERY = 0.05;        // s: how far ahead notes are set, and how often the timer looks
  const CROSS = 1.5;                       // s: one tune fading out and the other in

  // ---------------------------------------------------------------------------------------------------------------
  // The song as printed. "Chicago (That Toddling Town)", "Popular Standard Edition", Fred Fisher Inc., 224 W. 46th
  // St., New York; "Copyright 1922 by Fred Fisher Inc."; plate "Chicago 4". Read from the scans of the copy in York
  // University's John Arpin Sheet Music Collection (JAC004692, hdl.handle.net/10315/25784). Key of F, as printed.
  // Each note: pitch as printed in the treble clef (a man sings it an octave lower) / length / the syllable under it /
  // how it is sung. Lengths: w h q e whole, half, quarter, eighth; q. dotted; t an eighth of a triplet; a + is a tie
  // as printed. r is a rest, - the rest of a note tied over the bar line. The verse is in cut time, the chorus in
  // common time; the bars are the print's.
  // The sung sounds are in the ARPAbet (AA father, AE had, AH hud, AO hawed, EH head, ER heard, IH hid, IY heed,
  // UH hood, UW who'd; AY EY OW AW OY; AX the unstressed vowel; EL the l of "toddl'"), written as a singer runs the
  // words together at this pace: DX is the t between vowels ("bottom"), TQ and DQ a t or d not let go before the next
  // consonant, and a few are dropped as in speech ("jus' want to", "don' do").
  const CHORUS_PICKUP = 'F5/q/Chi-/SH.IH';
  const CHORUS = [
    'E5/q./ca-/K.AA D5/e+q/go,/G.OW F5/q/Chi-/SH.IH',
    'E5/q./ca-/K.AA D5/e+q/go,/G.OW A4/q/That/DH.AE.TQ',
    "Bb4/e/tod-/T.AA A4/e/dl'-/D.EL G4/e/ing/IH.NG C5/e+h/town,/T.AW.N",
    "Bb4/e/Tod-/T.AA A4/e/dl'-/D.EL G4/e/ing/IH.NG C5/e+q/Town,/T.AW.N Bb4/q/Chi-/SH.IH",
    'A4/q./ca-/K.AA G4/e+q/go,/G.OW Bb4/q/Chi-/SH.IH',
    "A4/q./ca-/K.AA G4/e+q/go,/G.OW E4/q/I'll/AY.L",
    'F4/e/show/SH.OW E4/e/you/Y.UW D4/e/a-/AX F4/e+h/round,/R.AW.N.D',
    'r/q A4/q/I/AY A4/q/love/L.AH.V G4/q/it,/IH.T',
    'F4/e/Betch/B.EH.CH G4/e/your/ER A4/e/bot-/B.AA Bb4/e/tom/DX.AX.M C5/e/dol-/D.AA D5/q/lar/L.ER C5/e/you/Y.UW',
    'E5/q/lose/L.UW.Z C5/e/the/DH.AX D5/e+e/blues/B.L.UW.Z C5/e/in/IH.N E5/q/Chi-/SH.IH',
    'A4/q./ca-/K.AA G4/e+q/go,/G.OW D5/q/Chi-/SH.IH',
    'A4/q./ca-/K.AA G4/e+q/go,/G.OW A4/q/The/DH.AX',
    'Bb4/q/town/T.AW.N C5/q/that/DH.AE.TQ A4/e/Bil-/B.IH G4/q./ly/L.IY',
    'Bb4/e/Sun-/S.AH.N C5/e/day/D.EY Bb4/e/could/K.UH.DQ A4/e+q/not/N.AA.TQ G4/q/shut/SH.AH.TQ',
    'C5/w+h/down,/D.AW.N',
    '-/h r/q F5/q/On/AA.N',
    'E5/q./State/S.T.EY.TQ D5/e+q/Street,/S.T.R.IY.T F5/q/That/DH.AE.TQ',
    'E5/q./Great/G.R.EY.TQ D5/e+q/Street,/S.T.R.IY.T A4/q/I/AY',
    'Bb4/e/just/JH.AH.S A4/e/want/W.AA.N G4/e/to/T.AX C5/e+h/say,/S.EY',
    'Bb4/e/Just/JH.AH.S A4/e/want/W.AA.N G4/e/to/T.AX C5/e+q/say,/S.EY Bb4/q/They/DH.EY',
    'A4/q./do/D.UW G4/e+q/things/TH.IH.NG.Z Bb4/q/they/DH.EY',
    "A4/q/don't/D.OW.N A4/q/do/D.UW G4/e/on/AA.N A4/q./Broad-/B.R.AO.DQ",
    'F4/w/way,/W.EY',
    'F#4/w/Say,/S.EY',
    'A4/e/They/DH.EY G4/q/have/HH.AE.V A4/e/the/DH.AX G4/q/time,/T.AY.M A4/e/The/DH.AX G4/e+e/time/T.AY.M',
    '-/e A4/e/of/AX.V G4/q/their/DH.EH.R G4/h/life,/L.AY.F',
    'D5/e/I/AY C5/q/saw/S.AO D5/e/a/AX C5/q/man/M.AE.N D5/e/he/HH.IY C5/e+e/danced/D.AE.N.S.TQ',
    '-/e D5/e/with/W.IH.DH C5/q/his/HH.IH.Z C5/q/wife,/W.AY.F F5/e/in/IH.N F5/e/Chi-/SH.IH',
    'E5/q./ca-/K.AA D5/e+q/go,/G.OW F5/q/Chi-/SH.IH',
    'E5/q/ca-/K.AA E5/q/go,/G.OW D5/e/my/M.AY E5/q/home/HH.OW.M F5/e+w/town./T.AW.N',
    '-/w',
    'r/w',                   // (the print's first ending: the piano alone, B dim and C7)
  ];
  // The verse, its first stanza (the print gives a second). Where the print offers a choice of octave on the long
  // notes ("me", "go": D5 or D4; "be": A4 or F4) the upper is taken. It is played here, not sung: its syllables go by
  // three to a beat, faster than this singer can be made to say them (see docs/DATA.md).
  const VERSE_PICKUP = 'F4/t/I/AY G4/t/got/G.AA A4/t/a/DX.AX';
  const VERSE = [
    'C5/q/gal,/G.AE.L F4/t/I/AY G4/t/got/G.AA A4/t/a/DX.AX D5/q/pal,/P.AE.L F4/t/I/AY G4/t/got/G.AA A4/t/a/DX.AX',
    'C5/q/chance,/CH.AE.N.S F4/t/I/AY G4/t/got/G.AA A4/t/a/DX.AX D5/q/dance,/D.AE.N.S F4/t/wait-/W.EY G4/t/ing/DX.IH.NG A4/t/for/F.ER',
    'D5/w+q/me,/M.IY',
    "-/q r/q r/q C4/t/I'm/AY.M D4/t/goin'/G.OW.N E4/t/to/T.AX",
    'G4/q/make,/M.EY.K C4/t/right/R.AY.TQ D4/t/to/T.AX E4/t/the/DH.AX A4/q/lake,/L.EY.K C4/t/There/DH.EH.R D4/t/with/W.IH.DH E4/t/the/DH.AX',
    'G4/q/boys,/B.OY.Z C4/t/in/IH.N D4/t/Ill-/IH.L E4/t/in-/AX.N A4/q/ois,/OY C4/t/I/AY D4/t/want/W.AA.N E4/t/to/T.AX',
    'A4/w+q/be,/B.IY',
    '-/q r/q r/q F4/t/You/Y.UW G4/t/may/M.EY A4/t/not/N.AA.TQ',
    'C5/q/care,/K.EH.R F4/t/For/F.ER G4/t/to/T.AX A4/t/be/B.IY D5/q/there,/DH.EH.R F4/t/But/B.AH G4/t/I/DX.AY A4/t/de-/D.IH',
    "C5/q/clare,/K.L.EH.R F4/t/You're/Y.ER G4/t/not/N.AA A4/t/A-/DX.AX D5/q/ware,/W.EH.R F4/t/Just/JH.AH.S G4/t/where/W.EH.R A4/t/to/T.AX",
    'D5/w+q/go,/G.OW',
    "-/q r/q r/q C4/t/When/W.EH.N D4/t/you're/Y.ER E4/t/in/IH.N",
    "G4/q/town,/T.AW.N C4/t/Just/JH.AH.S D4/t/call/K.AO.L E4/t/a-/AX A4/q/round,/R.AW.N.D C4/t/right/R.AY.TQ D4/t/there/DH.EH.R E4/t/I'm/AY.M",
    'G4/q/found,/F.AW.N.D C4/t/Real-/R.IY D4/t/ly/L.IY E4/t/you/Y.UW A4/q/ought/AO.TQ A4/q/to/T.AX',
    'F4/w+q/know:/N.OW',
    '-/q r/q r/q',
  ];
  // The harmony: the chord named over each beat ("Ukulele" in the print: F, D mi, A dim and so on), a bar to a line.
  const CHORUS_CHORDS = [
    'F F Dm F', 'F F Dm Adim', 'C7 C7 C7 Adim', 'C7 C7 C7 C7', 'Am Am C7 C7', 'Am Am C7 C7', 'F F F F', 'C7 C7 C7 C7',
    'F F F Dm', 'F F Dm F', 'G7 G7 G7 G7', 'G7 G7 G7 G7', 'Gm Gm Gm C7', 'Gm Gm Am C7', 'F F F Bdim', 'C7 C7 C7 C7',
    'F F Dm F', 'F F Dm Adim', 'C7 C7 C7 Adim', 'C7 C7 C7 C7', 'Am Am C7 C7', 'Am Am A#dim A#dim', 'Dm Dm Dm Dm', 'D7 D7 D7 D7',
    'Gm Gm Gm Gm', 'Gm Gm C7 G7', 'F F F F', 'F F F Bdim', 'C7 C7 C7 Gm', 'C7 C7 C7 C7', 'F F F F', 'Bdim Bdim C7 C7'];
  const VERSE_CHORDS = [
    'F F Dm Dm', 'F F Dm Dm', 'G7 G7 G7 G7', 'G7 G7 G7 G7', 'C7 C7 C7 C7', 'C7 C7 C7 C7', 'F F F F', 'F F F F',
    'F F Dm Dm', 'F F Dm Dm', 'G7 G7 G7 G7', 'G7 G7 G7 G7', 'C7 C7 C7 C7', 'C7 C7 C7 C7', 'F F F F', 'F F F F'];

  // ---------------------------------------------------------------------------------------------------------------
  // The arrangement (made here; nothing in it is from a recording or a later edition). A small dance band of the
  // song's own years: a tuba on the first and third beats, a banjo's chords on the second and fourth, brushes or a
  // woodblock with it, a clarinet and a muted trumpet answering the singer where he holds a note or rests.
  //   bars 1-4    an introduction from the verse's opening figure and the chorus's "toddling town"
  //   bars 5-36   the chorus, sung
  //   bars 37-52  the verse, the clarinet taking the tune as printed, the trumpet answering
  //   bars 53-68  the chorus from "On State Street", sung, and round again
  const INTRO_CHORDS = ['F F Dm Dm', 'G7 G7 G7 G7', 'C7 C7 C7 C7', 'C7 C7 C7 C7'];
  const INTRO_BASS = ['F2 - D2 -', 'G2 - D3 -', 'C3 - G2 -', 'C3 - G2 -'];
  const CHORUS_BASS = [
    'F2 - D2 -', 'F2 - D2 Eb2', 'E2 - C3 F#2', 'G2 - C3 -', 'A2 - C3 -', 'A2 - G2 -', 'F2 - C3 -', 'C3 - G2 -',
    'F2 - C3 D3', 'F2 - D3 C3', 'G2 - D3 -', 'G2 - B2 -', 'G2 - Bb2 C3', 'G2 - A2 C3', 'F2 - C3 B2', 'C3 - G2 -',
    'F2 - D2 -', 'F2 - D2 Eb2', 'E2 - C3 F#2', 'G2 - C3 -', 'A2 - C3 -', 'A2 - A#2 -', 'D3 - A2 -', 'D3 - F#2 -',
    'G2 - D3 -', 'G2 - D3 Db3', 'C3 - F2 -', 'F2 - A2 Ab2', 'G2 - C3 Bb2', 'C3 - G2 -', 'F2 - C3 -', 'B2 - C3 -'];
  const VERSE_BASS = [
    'F2 - D2 -', 'F2 - D2 -', 'G2 - D3 -', 'G2 - B2 -', 'C3 - G2 -', 'C3 - E2 -', 'F2 - C3 -', 'F2 - A2 -',
    'F2 - D2 -', 'F2 - D2 -', 'G2 - D3 -', 'G2 - B2 -', 'C3 - G2 -', 'C3 - E2 -', 'F2 - C3 -', 'F2 - C3 -'];
  // the banjo's chords, close under the tune
  const VOICING = { F: [57, 60, 65], Dm: [57, 62, 65], C7: [58, 60, 64], G7: [59, 62, 65], Am: [57, 60, 64], Gm: [58, 62, 67], D7: [57, 60, 66],
                    Adim: [57, 60, 63, 66], 'A#dim': [58, 61, 64, 67], Bdim: [59, 62, 65, 68] };
  // what the clarinet and the trumpet play, by bar of their section (1 the first)
  const INTRO_CLAR = { 1: 'C5/q F4/t G4/t A4/t D5/q F4/t G4/t A4/t', 2: 'D5/h', 3: 'D5/e C5/e Bb4/e E5/e+q' };
  const INTRO_TRPT = { 2: 'r/h B4/e D5/e F5/q', 3: 'Bb4/e A4/e G4/e C5/e+q' };
  const CHORUS_CLAR = {
    3: 'r/h E5/e G5/e A5/q', 7: 'r/h A5/e C6/e A5/e F5/e', 8: 'E5/q',
    15: 'r/q C5/e F5/e A5/e C6/e B5/e Ab5/e', 16: 'G5/q. E5/e C5/q',
    19: 'r/h G5/e E5/e F#5/q', 23: 'r/q A5/e F5/e D5/e F5/e A5/q', 24: 'r/q C6/e A5/e F#5/e A5/e D5/q',
    31: 'r/q C6/e A5/e F5/e A5/e C6/q' };
  const TURN_TRPT = ['B4/q D5/q E5/q', 'B4/q D5/q E5/q G5/q'];      // the last bar of the chorus: before the verse, and before the introduction
  const VERSE_TRPT = {
    3: 'r/q G4/e B4/e D5/e F5/e D5/q', 4: 'r/q B4/q G4/q', 7: 'r/q C5/e A4/e C5/e F5/e A5/q', 8: 'r/q F5/q C5/q',
    11: 'r/q B4/e D5/e F5/e D5/e G5/q', 12: 'r/q F5/q D5/q', 15: 'r/q A4/e C5/e F5/e A5/e C6/q', 16: 'r/q A5/q F5/q' };
  const BARS = 68, LOOP = BARS * 4 * BEAT;

  const DUR = { w: 24, h: 12, 'h.': 18, q: 6, 'q.': 9, e: 3, t: 2 };
  const ticks = (s) => s.split('+').reduce((a, x) => a + DUR[x], 0);
  const STEP = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
  const midi = (s) => 12 * (+s[s.length - 1] + 1) + STEP[s[0]] + (s[1] === '#' ? 1 : s[1] === 'b' ? -1 : 0);
  const hz = (m) => 440 * Math.pow(2, (m - 69) / 12);
  const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
  // when a tick falls, in seconds from the top (only the eighth on the off-beat is moved by the lilt; triplets are even)
  const clock = (beat, swing) => (p) => { const b = Math.floor(p / TQ), r = p - b * TQ; return (b + (r === 3 ? swing : r / TQ)) * beat; };
  const tsec = clock(BEAT, SWING);
  // a bar's notes from tick p on
  function parse(str, p) {
    const out = [];
    for (const tok of str.split(' ')) {
      if (!tok) continue;
      const q = tok.split('/'), d = ticks(q[1]);
      if (q[0] !== 'r' && q[0] !== '-') out.push({ p, d, m: midi(q[0]), text: q[2] || '', ph: q[3] ? q[3].split('.') : null });
      p += d;
    }
    return out;
  }
  const tune = (pickup, bars) => { let out = parse(pickup, -ticks(pickup.split(' ').map((x) => x.split('/')[1]).join('+'))); bars.forEach((b, k) => { out = out.concat(parse(b, k * BAR)); }); return out; };

  // The whole piece: what is sung (notes with their syllables) and what the band plays (notes with instrument and
  // loudness), in seconds from the top.
  let piece = null;
  function score() {
    if (piece) return piece;
    const band = [], sung = [];
    if (opts.notes) { const notes = opts.notes.map((n) => Object.assign({ hz: hz(n.m), beat: 0, long: true }, n)); piece = { band, singers: [singer(opts.who || MAN, notes)], lead: notes.map((n) => ({ t: n.t0, d: n.t1 - n.t0 })) }; return piece; }      // (a render of test syllables)
    const note = (i, p, d, m, v, art) => band.push({ t: tsec(p), d: Math.max(0.05, (tsec(p + d) - tsec(p)) * art), m, i, v });
    const line = (i, bar, str, v, art) => { const ev = parse(str, bar * BAR); ev.forEach((e, k) => note(i, e.p, e.d, e.m, v, k === ev.length - 1 ? Math.min(art, 0.8) : art)); };
    const lines = (i, bar0, obj, v, art) => { for (const k in obj) line(i, bar0 + (+k) - 1, obj[k], v, art); };
    // tuba and banjo from a chord chart and a bass line; `quiet`: the verse, lighter, with the woodblock for the brushes
    const rhythm = (bar0, chords, bass, quiet, rest) => chords.forEach((ch, k) => {
      const c = ch.split(' '), bs = bass[k].split(' '), p = (bar0 + k) * BAR;
      bs.forEach((x, j) => { if (x !== '-' && !(rest && rest(k, j))) note('tuba', p + j * TQ, j === 3 ? 4 : 5, midi(x), quiet ? 0.8 : j === 3 ? 0.8 : 1, 1); });
      for (const j of [1, 3]) {
        if (rest && rest(k, j)) continue;
        VOICING[c[j]].forEach((m, n) => band.push({ t: tsec(p + j * TQ) + 0.009 * n, d: 0.1, m, i: 'banjo', v: (quiet ? 0.7 : 1) * (j === 3 ? 0.9 : 1) }));
        band.push(quiet ? { t: tsec(p + j * TQ), d: 0.05, m: j === 1 ? 86 : 81, i: 'block', v: 0.8 } : { t: tsec(p + j * TQ), i: 'brush', v: j === 1 ? 1 : 0.8 });
      }
    });
    // the introduction: the band stops on the third beat of its last bar and leaves the singer's first note alone
    rhythm(0, INTRO_CHORDS, INTRO_BASS, false, (k, j) => k === 3 && j === 3);
    lines('clar', 0, INTRO_CLAR, 0.95, 0.95); lines('trpt', 0, INTRO_TRPT, 0.9, 0.9);
    // the chorus, sung
    const chorus = tune(CHORUS_PICKUP, CHORUS);
    rhythm(4, CHORUS_CHORDS, CHORUS_BASS, false);
    lines('clar', 4, CHORUS_CLAR, 0.8, 0.93); line('trpt', 4 + 31, TURN_TRPT[0], 0.8, 0.85);
    for (const e of chorus) sung.push(Object.assign({}, e, { p: e.p + 4 * BAR }));
    // the verse: the clarinet has the tune (its pick-up in the chorus's last bar), the trumpet answers
    rhythm(36, VERSE_CHORDS, VERSE_BASS, true);
    for (const e of tune(VERSE_PICKUP, VERSE)) note('clar', e.p + 36 * BAR, e.d, e.m, 1, e.d >= 6 ? 0.9 : 0.97);
    lines('trpt', 36, VERSE_TRPT, 0.75, 0.88);
    // the chorus from its seventeenth bar, sung (its pick-up, "On", in the verse's last bar)
    rhythm(52, CHORUS_CHORDS.slice(16), CHORUS_BASS.slice(16), false);
    const late = {}; for (const k in CHORUS_CLAR) if (+k > 16) late[+k - 16] = CHORUS_CLAR[k];
    lines('clar', 52, late, 0.8, 0.93); line('trpt', 52 + 15, TURN_TRPT[1], 0.8, 0.85);
    for (const e of chorus) if (e.p >= 16 * BAR - TQ) sung.push(Object.assign({}, e, { p: e.p + 36 * BAR }));
    band.sort((a, b) => a.t - b.t);
    const notes = sung.map((e) => ({ t0: tsec(e.p), t1: tsec(e.p + e.d), hz: hz(e.m - 12), m: e.m - 12, ph: e.ph, text: e.text, beat: (e.p % BAR) / TQ, long: e.d >= 9 }));
    // the melody: the singer's, and the clarinet's in the introduction and the verse
    const lead = notes.map((e) => ({ t: e.t0, d: e.t1 - e.t0 })).concat(band.filter((e) => e.i === 'clar' && (e.t < tsec(4 * BAR) || (e.t >= tsec(36 * BAR - TQ * 4) && e.t < tsec(52 * BAR))))).sort((a, b) => a.t - b.t);
    piece = { band, singers: [singer(MAN, notes)], lead };
    return piece;
  }

  // ---------------------------------------------------------------------------------------------------------------
  // The singer. A voice made as speech synthesizers of the formant kind are made (Klatt, "Software for a
  // cascade/parallel formant synthesizer", J. Acoust. Soc. Am. 67, 1980): a train of glottal pulses at the note's
  // pitch, through five resonators in a row, one for each formant of the vocal tract; the vowel is where the first
  // three stand. Noise through the same resonators is breath (h, and the puff after p, t, k); noise through a bank of
  // filters past them is the hiss of s, sh, ch, f, th and the burst of a stop; a low hum beside them is the murmur
  // of m, n, ng and the voice heard through closed lips in b, d, g. This voice is not FM: an FM voice puts its
  // formants on harmonics of the note, and cannot slide them between vowels as speech does.
  //  - Vowels: the first three formants are the averages Peterson and Barney measured for 33 men ("Control methods
  //    used in a study of the vowels", J. Acoust. Soc. Am. 24, 1952, Table II). Their bandwidths began as Klatt's (his
  //    Table II) and were then set, none under 60 Hz, so that the second and third formants come out about as far
  //    under the first as Peterson and Barney's same table has them. The two ends of each diphthong, and the
  //    consonants (their formants, and which of the hiss's bands sound), are Klatt's Tables II and III. The fourth
  //    and fifth formants stay at Klatt's 3300 and 3750 Hz.
  //  - AX (the unstressed vowel), EL, the l and r that end a syllable, ng, and the velar stops before a back vowel
  //    are not in those tables: ASSUMED, from the neighbouring entries. So are the lengths of the consonants and of
  //    the slides between sounds (of the order speech has, kept short for singing at this pace).
  // [F1, F2, F3, B1, B2, B3] in Hz
  const VOW = {
    IY: [270, 2290, 3010, 90, 100, 200], IH: [390, 1990, 2550, 60, 100, 140], EH: [530, 1840, 2480, 60, 90, 140],
    AE: [660, 1720, 2410, 70, 110, 220], AA: [730, 1090, 2440, 130, 80, 160], AO: [570, 840, 2410, 90, 100, 90],
    AH: [640, 1190, 2390, 80, 80, 140], UH: [440, 1020, 2240, 100, 80, 120], UW: [300, 870, 2240, 90, 80, 100],
    ER: [490, 1350, 1690, 100, 80, 120], AX: [540, 1350, 2450, 80, 90, 150], EL: [430, 900, 2750, 70, 100, 250] };
  const DIPH = {
    AY: [[660, 1200, 2550, 100, 80, 200], [400, 1880, 2500, 70, 100, 200]], AW: [[640, 1230, 2550, 80, 80, 140], [420, 940, 2350, 80, 80, 120]],
    OY: [[550, 960, 2400, 80, 80, 130], [360, 1820, 2450, 60, 80, 160]], EY: [[480, 1720, 2520, 70, 100, 200], [330, 2020, 2600, 60, 100, 200]],
    OW: [[540, 1100, 2300, 80, 80, 120], [450, 900, 2300, 80, 80, 120]] };
  const F45 = [[3300, 250], [3750, 200]];
  // consonants: where the formants stand in them, and from where they set out into the vowel
  const CON = {
    W: [290, 610, 2150, 60, 80, 120], Y: [260, 2070, 3020, 60, 250, 500], R: [310, 1060, 1380, 70, 100, 120], L: [310, 1050, 2880, 60, 100, 280],
    F: [340, 1100, 2080, 200, 120, 150], V: [220, 1100, 2080, 60, 90, 120], TH: [320, 1290, 2540, 200, 90, 200], DH: [270, 1290, 2540, 60, 80, 170],
    S: [320, 1390, 2530, 200, 80, 200], Z: [240, 1390, 2530, 70, 80, 180], SH: [300, 1840, 2750, 200, 100, 300],
    CH: [350, 1800, 2820, 200, 90, 300], JH: [260, 1800, 2820, 60, 80, 270],
    P: [400, 1100, 2150, 300, 150, 220], B: [200, 1100, 2150, 60, 110, 130], T: [400, 1600, 2600, 300, 120, 250], D: [200, 1600, 2600, 60, 100, 170],
    K: [300, 1990, 2850, 250, 160, 330], G: [200, 1990, 2850, 60, 150, 280],
    M: [480, 1270, 2130, 60, 200, 200], N: [480, 1340, 2470, 60, 300, 300], NG: [480, 1900, 2600, 60, 300, 300],
    HH: null, DX: [250, 1600, 2600, 60, 100, 170], TQ: [400, 1600, 2600, 300, 120, 250], DQ: [200, 1600, 2600, 60, 100, 170] };
  // the hiss: Klatt's amplitudes (dB) of the bands at the third to sixth formants (2, the second, for k and g before a
  // back vowel), and b for no band at all
  const HISS = {
    S: { 6: 52, g: 4.8 }, Z: { 6: 52, g: 4.8 }, SH: { 3: 57, 4: 48, 5: 48, 6: 46, g: 7.5 }, CH: { 3: 44, 4: 60, 5: 53, 6: 53, g: 4.1 }, JH: { 3: 44, 4: 60, 5: 53, 6: 53, g: 4.1 },
    T: { 3: 30, 4: 45, 5: 57, 6: 63, g: 1.5 }, D: { 3: 47, 4: 60, 5: 62, 6: 60, g: 2 }, K: { 3: 53, 4: 43, 5: 45, 6: 45, g: 2.2 }, G: { 3: 53, 4: 43, 5: 45, 6: 45, g: 2.6 },
    KB: { 2: 60, 3: 40, g: 5.5 }, P: { b: 63, g: 0.6 }, B: { b: 63, g: 1 }, F: { b: 57, g: 0.8 }, V: { b: 57, g: 0.8 }, TH: { 6: 28, b: 48, g: 1.25 }, DH: { 6: 28, b: 48, g: 1.25 } };
  // (g: each one's own factor, set so that it comes out about as far under a vowel as Fletcher's table of the powers of
  // the speech sounds has it, "Speech and Hearing in Communication", 1953, as recalled, the hisses and bursts a few dB
  // over that for a singer heard over a band: docs/DATA.md has what was measured)
  const BANDS = ['2', '3', '4', '5', '6', 'b'];
  const BAND_HZ = { 2: [1500, 6], 3: [2750, 9], 4: [3300, 13], 5: [3750, 16], 6: [5600, 2.4] };      // Hz, Q (the sixth higher and broader than Klatt's 4900 Hz, whose machine stopped at 5 kHz: ASSUMED)
  // how long each consonant takes before its vowel, and after it (s); pressed for time, down to 45 per cent of this
  const ONSET = { P: 0.085, T: 0.09, K: 0.095, B: 0.06, D: 0.06, G: 0.065, DX: 0.03, S: 0.095, SH: 0.1, F: 0.08, TH: 0.075, Z: 0.065, V: 0.055, DH: 0.05, HH: 0.065,
                  CH: 0.105, JH: 0.08, M: 0.07, N: 0.065, W: 0.075, Y: 0.07, R: 0.075, L: 0.06 };
  const CODA = { P: 0.07, T: 0.07, K: 0.075, TQ: 0.05, D: 0.06, DQ: 0.05, G: 0.06, S: 0.09, SH: 0.09, F: 0.085, TH: 0.07, Z: 0.07, V: 0.06, DH: 0.055, CH: 0.105, JH: 0.12,
                 M: 0.08, N: 0.075, NG: 0.08, L: 0.075, R: 0.085 };
  const VOT = { P: 0.03, T: 0.04, K: 0.048 }, BURST = { P: 0.008, T: 0.014, K: 0.02, B: 0.007, D: 0.01, G: 0.014 };
  const PLACE = { M: 'B', N: 'D', NG: 'G' };
  const ASP = 0.23, HISS_LEVEL = 0.5, BAR_HUM = 0.3, MURMUR = 0.8;      // breath, hiss, the hum behind b d g, the murmur of m n ng: against a vowel's 1 (set by measurement: docs/DATA.md)
  const AIR = 0.15;                        // the breath that stays in a sung vowel, against the breath of an h (ASSUMED)
  // How the words are said. PLAIN is all of the above: "Chicago", whose words go by fast. CLEAR is for a slow song, where there
  // is time to say them with care ("Daisy Bell"):
  //  - LEAN: beside a hiss the second formant stands where the vowel draws it, as in speech: at a place of the hiss's own [Hz
  //    for the man], and from there this fraction of the way to the vowel's (the "locus equations" of the phoneticians: the
  //    figures are ASSUMED, of their order). In PLAIN it stands at Klatt's one figure for every vowel; before "ee" that makes it
  //    climb from low down as it does out of an m or a w, and "Daisy" was heard as "Day me", "seat" as "sweet".
  //  - longer consonants, with more breath after p, t and k (VOT, ASP), and more hiss and less voice in z, v and the th of "the"
  //    (BUZZ: the voice in them, against the vowel; RUB: their hiss, against the table's);
  //  - d let go more softly, with more of the voice behind it (HUM), so that "do" is not "too";
  //  - EY nearer an "ee" than Klatt's, which held for a whole bar is an "eh" (between his and what is measured of men today).
  // Set by asking a speech recognizer what it heard (docs/DATA.md), none by ear.
  const PLAIN = { ONSET, CODA, VOT, HISS, LEAN: null, BUZZ: { Z: 0.3, V: 0.25, DH: 0.22 }, RUB: 0.5, HUM: BAR_HUM, ASP };
  const CLEAR = {
    ONSET: { ...ONSET, P: 0.115, T: 0.125, K: 0.13, B: 0.075, D: 0.075, G: 0.08, S: 0.125, SH: 0.13, F: 0.11, TH: 0.1, Z: 0.1, V: 0.08, DH: 0.065, HH: 0.09,
             CH: 0.13, JH: 0.11, M: 0.09, N: 0.085, W: 0.09, Y: 0.085, R: 0.09, L: 0.08 },
    CODA: { ...CODA, P: 0.09, T: 0.1, K: 0.1, D: 0.075, S: 0.12, SH: 0.12, F: 0.115, Z: 0.1, V: 0.08, JH: 0.15, M: 0.1, N: 0.095, L: 0.095, R: 0.1 },
    VOT: { P: 0.05, T: 0.062, K: 0.068 }, HISS: { ...HISS, D: { ...HISS.D, g: 1 } },
    LEAN: { S: [1800, 0.42], Z: [1800, 0.42], SH: [1900, 0.35], CH: [1900, 0.35], JH: [1900, 0.35], TH: [1450, 0.45], DH: [1450, 0.45], F: [900, 0.8], V: [900, 0.8] },
    BUZZ: { Z: 0.2, V: 0.22, DH: 0.2 }, RUB: 0.7, HUM: 0.55, ASP: 0.35 };
  // Whose voice it is. The man's is the one described above. The woman's (she sings in "Daisy Bell", web/daisy_music.js) has the
  // vowels of the 28 women in the same table of Peterson and Barney; the rest of hers is the man's made smaller, as those
  // vowels are to his: a shorter throat and mouth, every formant a sixth higher (ASSUMED, with the two below). Where the note
  // is above the first formant of its vowel she opens her mouth until the formant stands at the note, as trained sopranos do
  // (Sundberg, "Formant technique in a professional female singer", Acustica 32, 1975: recalled). Her pulse opens for longer
  // and shuts more gently. size: how much higher her formants stand; pulse: for how much of the period the vocal folds open,
  // and shut; vib, vibRate: cents each way on a held note, and times a second; turn: s, the round of the pitch's slow wander.
  const scaled = (f, k) => (k === 1 ? f : f && [f[0] * (1 + (k - 1) * 0.9), f[1] * k, f[2] * k, f[3] * 1.15, f[4] * 1.15, f[5] * 1.15]);
  const MAN = { VOW, DIPH, CON, F45, say: PLAIN, size: 1, pulse: [0.40, 0.16], vib: 30, vibRate: 5.6, turn: 11 };
  const WOMAN = (() => {
    const size = 1.17, all = (tab) => Object.fromEntries(Object.entries(tab).map(([n, f]) => [n, f && f[0].length ? f.map((x) => scaled(x, size)) : scaled(f, size)]));
    const hers = { IY: [310, 2790, 3310], IH: [430, 2480, 3070], EH: [610, 2330, 2990], AE: [860, 2050, 2850], AA: [850, 1220, 2810],
                   AO: [590, 920, 2710], UH: [470, 1160, 2680], UW: [370, 950, 2670], AH: [760, 1400, 2780], ER: [500, 1640, 1960] };
    const v = all(VOW); for (const n in hers) v[n].splice(0, 3, ...hers[n]);
    return { VOW: v, DIPH: all(DIPH), CON: all(CON), F45: F45.map(([f, b]) => [f * size, b * 1.15]), say: PLAIN, size, pulse: [0.44, 0.20], vib: 38, vibRate: 6, turn: 13, opens: true };
  })();
  const clearly = (who) => ({ ...who, say: CLEAR, DIPH: { ...who.DIPH, EY: [[470, 1950, 2600, 70, 100, 200], [330, 2150, 2750, 60, 100, 200]].map((f) => scaled(f, who.size)) } });

  // The glottal pulse: the flow through the vocal folds opening over 40 per cent of the period and closing over 16
  // (Rosenberg's pulse, "Effect of glottal pulse shape on the quality of natural vowels", J. Acoust. Soc. Am. 49,
  // 1971), as the lips radiate it (its slope): harmonics falling 6 dB an octave.
  const NH = 64;
  function glottis(who) {
    if (who.glot) return who.glot;
    const N = 2048, x = new Float64Array(N), Tp = who.pulse[0] * N, Tn = who.pulse[1] * N;
    for (let n = 0; n < N; n++) x[n] = n < Tp ? 3 * (n / Tp) ** 2 - 2 * (n / Tp) ** 3 : n < Tp + Tn ? 1 - ((n - Tp) / Tn) ** 2 : 0;
    const re = new Float32Array(NH + 1), im = new Float32Array(NH + 1), amp = new Float64Array(NH + 1);
    for (let k = 1; k <= NH; k++) {
      let a = 0, b = 0;
      for (let n = 0; n < N; n++) { const d = x[n] - x[(n + N - 1) % N], w = 2 * Math.PI * k * n / N; a += d * Math.cos(w); b += d * Math.sin(w); }
      re[k] = a; im[k] = b; amp[k] = Math.hypot(a, b);
    }
    who.glot = { re, im, amp }; return who.glot;
  }
  // how loud a vowel comes out at a pitch: the harmonics through the five resonators (used to even the notes out)
  const tract = (f, v, F45) => { let g = 1; for (let k = 0; k < 5; k++) { const F = k < 3 ? v[k] : F45[k - 3][0], B = k < 3 ? v[k + 3] : F45[k - 3][1], r = f / F; g /= Math.sqrt((1 - r * r) ** 2 + (r * B / F) ** 2); } return g; };
  function loud(f0, v, who) { const a = glottis(who).amp; let e = 0; for (let k = 1; k <= NH && k * f0 < 6000; k++) e += (a[k] * tract(k * f0, v, who.F45)) ** 2; return Math.sqrt(e) / a[1]; }
  const LOUD_REF = 3.2;

  // sing(notes): the singer's every movement for the whole piece, as tracks of [time, value] joined by straight lines:
  // pitch f0 (Hz) and vibrato (cents); voicing av, breath ah, murmur an; the three formants F1-F3 and the sharpness of
  // each (Q1-Q3, in dB as a Web Audio low-pass takes it); the hiss's bands a2-a6 and ab.
  const TRACKS = ['f0', 'vib', 'av', 'ah', 'an', 'F1', 'F2', 'F3', 'Q1', 'Q2', 'Q3', 'a2', 'a3', 'a4', 'a5', 'a6', 'ab'];
  const qdb = (f, b) => 20 * Math.log10(f / b);
  function sing(notes, who) {
    const { VOW, DIPH, CON } = who, { ONSET, CODA, VOT, HISS, LEAN, BUZZ, RUB, HUM, ASP } = who.say, BACK = 1500 * who.size;      // (BACK: a vowel whose second formant stands under this is a back one)
    const T = {}; for (const n of TRACKS) T[n] = [];
    const rest = VOW.AX;
    const start = { f0: notes[0].hz, vib: 0, av: 0, ah: 0, an: 0, F1: rest[0], F2: rest[1], F3: rest[2], Q1: qdb(rest[0], rest[3]), Q2: qdb(rest[1], rest[4]), Q3: qdb(rest[2], rest[5]), a2: 0, a3: 0, a4: 0, a5: 0, a6: 0, ab: 0 };
    for (const n of TRACKS) T[n].push([0, start[n]]);
    // go(name, a, b, v): stay as it is until a, then move to v by b
    const go = (name, a, b, v) => {
      const tr = T[name], last = tr[tr.length - 1];
      if (a > last[0] + 1e-4) tr.push([a, last[1]]);
      tr.push([Math.max(b, tr[tr.length - 1][0] + 0.001), v]);
    };
    const form = (a, b, f) => { go('F1', a, b, f[0]); go('F2', a, b, f[1]); go('F3', a, b, f[2]); go('Q1', a, b, qdb(f[0], f[3])); go('Q2', a, b, qdb(f[1], f[4])); go('Q3', a, b, qdb(f[2], f[5])); };
    const hiss = (a, b, spec, g) => { for (const k of BANDS) go('a' + k, a, b, spec && spec[k] ? g * HISS_LEVEL * (spec.g || 1) * Math.pow(10, (spec[k] - 60) / 20) : 0); };
    const mix = (loc, v, k) => loc.map((x, j) => j < 3 ? x + k * (v[j] - x) : x);
    const wide = (v, b1) => [v[0], v[1], v[2], b1, v[4], v[5]];
    // where a stop's formants point: Klatt's are for a front vowel; before or after a back one a k or g is made farther back
    const locus = (c, v) => { const base = c === 'TQ' ? 'T' : c === 'DQ' ? 'D' : c; return (base === 'K' || base === 'G') && v[1] < BACK ? [CON[base][0], clamp(v[1] + 450 * who.size, 1250 * who.size, 1700 * who.size), 2300 * who.size, CON[base][3], CON[base][4], CON[base][5]] : CON[base]; };

    // where the formants stand in a hiss beside a vowel
    const beside = (c, v) => { const f = CON[c], l = LEAN && LEAN[c]; return l ? [f[0], l[0] * who.size + l[1] * (v[1] - l[0] * who.size), f[2] + l[1] * (v[2] - f[2]), f[3], f[4], f[5]] : f; };

    const syl = notes.map((n) => { const k = n.ph.findIndex((x) => VOW[x] || DIPH[x]); return { n, on: n.ph.slice(0, k), nuc: n.ph[k], co: n.ph.slice(k + 1) }; });
    const sum = (list, tab) => list.reduce((a, c) => a + tab[c], 0);
    syl.forEach((s, i) => {
      const nx = syl[i + 1], pv = syl[i - 1];
      s.legato = !!nx && nx.n.t0 - s.n.t1 < 0.08;      // the next syllable follows at once
      s.first = !pv || !pv.legato;                     // the first of a phrase
      s.v1 = DIPH[s.nuc] ? DIPH[s.nuc][0] : VOW[s.nuc]; s.v2 = DIPH[s.nuc] ? DIPH[s.nuc][1] : s.v1;
      if (who.opens) { const mouth = (v) => [Math.max(v[0], s.n.hz), ...v.slice(1)]; s.v1 = mouth(s.v1); s.v2 = mouth(s.v2); }
    });
    // time: the vowel begins on the note; the consonants before it are taken from the end of the note before
    syl.forEach((s, i) => {
      const nx = syl[i + 1], co = sum(s.co, CODA);
      if (s.sOn === undefined) s.sOn = 1;
      if (s.legato) {
        const on = sum(nx.on, ONSET), ioi = nx.n.t0 - s.n.t0, room = ioi - Math.max(0.05, 0.42 * ioi), k = on + co > 0 ? clamp(room / (on + co), 0.45, 1) : 1;
        s.sCo = k; nx.sOn = k; s.vEnd = nx.n.t0 - k * (on + co);
      } else {
        const len = s.n.t1 - s.n.t0, k = co > 0 ? clamp((len - Math.max(0.05, 0.45 * len)) / co, 0.5, 1) : 1;
        s.sCo = k; s.vEnd = s.n.t1 - k * co - (len > 0.5 ? 0.04 : 0.01);
      }
      s.vEnd = Math.max(s.vEnd, s.n.t0 + 0.04);
    });

    let voiced = false;                    // is the voice sounding as the next thing begins
    // a consonant before the vowel, from a to b; nextF: the formants of what follows it. Says how the vowel is to begin.
    const before = (c, a, b, nextF, L, afterS) => {
      const d = b - a;
      if (c === 'P' || c === 'T' || c === 'K') {
        const vot = afterS ? 0.012 : Math.min(VOT[c], 0.5 * d), rel = b - vot, loc = locus(c, nextF), back = c === 'K' && nextF[1] < BACK;
        go('av', a, a + 0.012, 0); go('an', a, a + 0.012, 0); go('ah', a, a + 0.01, 0); hiss(a, a + 0.008, null, 0);
        form(a, a + Math.min(0.03, d / 2), mix(loc, nextF, 0.25));
        hiss(rel, rel + 0.002, back ? HISS.KB : HISS[c], afterS ? 0.6 * L : L); hiss(rel + 0.6 * BURST[c], rel + BURST[c] + 0.008, null, 0);
        if (!afterS) { go('ah', rel + 0.002, rel + 0.008, ASP * L); go('ah', b - 0.006, b + 0.014, 0); }
        form(rel, b, wide(mix(loc, nextF, 0.7), 250));
        voiced = false; return { tF: 0.03, tA: 0.02 };
      }
      if (c === 'B' || c === 'D' || c === 'G') {
        const rel = b - 0.006, loc = locus(c, nextF);
        go('av', a, a + 0.012, 0); go('an', a + 0.004, a + 0.016, HUM * L); go('ah', a, a + 0.01, 0); hiss(a, a + 0.008, null, 0);
        form(a, a + Math.min(0.03, d / 2), mix(loc, nextF, 0.2));
        hiss(rel, rel + 0.002, c === 'G' && nextF[1] < BACK ? HISS.KB : HISS[c], 0.45 * L); hiss(rel + 0.5 * BURST[c], rel + BURST[c] + 0.004, null, 0);
        go('an', rel, rel + 0.012, 0);
        voiced = false; return { tF: 0.045, tF1: 0.02, tA: 0.015 };
      }
      if (c === 'DX') {
        go('av', a, a + 0.008, 0.3 * L); form(a, a + 0.012, mix(CON.DX, nextF, 0.5));
        voiced = true; return { tF: 0.022, tA: 0.012 };
      }
      if (c === 'S' || c === 'SH' || c === 'F' || c === 'TH') {
        go('av', a, a + 0.015, 0); go('an', a, a + 0.015, 0); go('ah', a, a + 0.01, 0);
        form(a + 0.01, a + 0.035, beside(c, nextF));
        hiss(a + 0.004, a + 0.024, HISS[c], L); hiss(b - 0.02, b + 0.004, null, 0);
        voiced = false; return { tF: 0.04, tA: 0.022 };
      }
      if (c === 'Z' || c === 'V' || c === 'DH') {
        go('av', a, a + 0.015, BUZZ[c] * L); go('an', a, a + 0.015, 0.12 * L); go('ah', a, a + 0.01, 0);
        form(a, a + 0.025, beside(c, nextF));
        hiss(a + 0.004, a + 0.02, HISS[c], RUB * L); hiss(b - 0.015, b + 0.004, null, 0);
        go('an', b - 0.01, b + 0.01, 0);
        voiced = true; return { tF: 0.035, tA: 0.015 };
      }
      if (c === 'HH') {
        go('av', a, a + 0.015, 0); go('an', a, a + 0.015, 0);
        form(a, a + 0.02, wide(nextF, 300));
        go('ah', a + 0.004, a + 0.02, 1.1 * ASP * L); go('ah', b - 0.006, b + 0.016, 0);
        voiced = false; return { tF: 0.02, tA: 0.025 };
      }
      if (c === 'CH' || c === 'JH') {
        const rel = a + (c === 'CH' ? 0.42 : 0.5) * d;
        go('av', a, a + 0.012, 0); go('ah', a, a + 0.01, 0); hiss(a, a + 0.008, null, 0);
        if (c === 'JH') { go('an', a + 0.004, a + 0.016, HUM * L); go('an', rel, rel + 0.012, 0); } else go('an', a, a + 0.012, 0);
        form(a, a + 0.03, beside(c, nextF));
        hiss(rel, rel + 0.004, HISS[c], (c === 'CH' ? 1 : 0.7) * L); hiss(b - 0.025, b + 0.004, null, 0);
        voiced = false; return { tF: 0.04, tA: 0.02 };
      }
      if (c === 'M' || c === 'N') {
        form(a, a + 0.012, CON[c]); go('av', a, a + 0.012, 0.25 * L); go('an', a, a + 0.012, MURMUR * L); go('ah', a, a + 0.01, 0);
        go('an', b - 0.004, b + 0.008, 0);
        form(b - 0.004, b + 0.006, mix(CON[PLACE[c]], nextF, 0.5));
        voiced = true; return { tF: 0.035, tA: 0.012, tv: b + 0.006 };
      }
      // w, y, r, l: the formants stand in the consonant, then slide to the vowel across the beat
      const tr = c === 'L' ? 0.045 : 0.07;
      form(a, a + Math.min(0.03, 0.5 * d), CON[c]);
      go('av', a, a + 0.02, (c === 'L' ? 0.8 : c === 'W' ? 0.85 : 1) * L); go('an', a, a + 0.02, 0); go('ah', a, a + 0.012, 0);
      voiced = true; return { tF: tr, tA: 0.03, tv: b - 0.35 * tr };
    };
    // a consonant after the vowel, from a to b; lastF: the vowel's formants as it ends; pause: nothing follows at once
    const after = (c, a, b, lastF, L, pause) => {
      const d = b - a;
      if (c === 'P' || c === 'T' || c === 'K' || c === 'TQ') {
        const ap = Math.min(0.03, 0.4 * d), loc = locus(c, lastF);
        form(a, a + ap, mix(loc, lastF, 0.45)); go('av', a + ap - 0.006, a + ap + 0.008, 0); go('an', a + ap - 0.006, a + ap + 0.008, 0);
        if (c !== 'TQ') {      // let go: a small burst and a breath (before a pause, after the tongue has held a moment)
          const rel = pause ? a + ap + 0.055 : b - 0.022;
          hiss(rel, rel + 0.002, c === 'K' && lastF[1] < BACK ? HISS.KB : HISS[c], 0.55 * L); hiss(rel + 0.008, rel + 0.02, null, 0);
          go('ah', rel + 0.002, rel + 0.008, 0.4 * ASP * L); go('ah', rel + 0.014, b + 0.006, 0);
        }
        voiced = false; return;
      }
      if (c === 'D' || c === 'DQ' || c === 'G') {
        const ap = Math.min(0.03, 0.4 * d), loc = locus(c, lastF);
        form(a, a + ap, mix(loc, lastF, 0.45)); go('av', a + ap - 0.006, a + ap + 0.008, 0);
        go('an', a + ap, a + ap + 0.012, HUM * L); go('an', b - 0.014, b, 0);
        if (c !== 'DQ' && pause) { hiss(b, b + 0.002, HISS[c], 0.3 * L); hiss(b + 0.006, b + 0.014, null, 0); }
        voiced = false; return;
      }
      if (c === 'S' || c === 'SH' || c === 'F' || c === 'TH' || c === 'CH') {
        form(a, a + 0.03, beside(c, lastF)); go('av', a, a + 0.02, 0); go('an', a, a + 0.02, 0);
        const on = c === 'CH' ? a + 0.4 * d : a + 0.008;
        hiss(on, on + (c === 'CH' ? 0.004 : 0.02), HISS[c], L); hiss(b - 0.025, b, null, 0);
        voiced = false; return;
      }
      if (c === 'JH') {        // the tongue shuts, the voice hums on behind it, and it is let go into a short hiss ("marriage")
        const ap = Math.min(0.03, 0.25 * d), rel = a + 0.45 * d;
        form(a, a + ap, beside(c, lastF)); go('av', a + ap - 0.006, a + ap + 0.008, 0);
        go('an', a + ap, a + ap + 0.012, HUM * L); go('an', rel, rel + 0.012, 0);
        hiss(rel, rel + 0.004, HISS[c], 0.7 * L); hiss(b - 0.025, b, null, 0);
        voiced = false; return;
      }
      if (c === 'Z' || c === 'V' || c === 'DH') {
        form(a, a + 0.03, beside(c, lastF)); go('av', a, a + 0.02, BUZZ[c] * L); go('an', a, a + 0.02, 0.12 * L);
        hiss(a + 0.008, a + 0.025, HISS[c], RUB * L); hiss(b - 0.02, b, null, 0);
        voiced = true; return;
      }
      if (c === 'M' || c === 'N' || c === 'NG') {
        const ap = Math.min(0.03, 0.3 * d), t = a + ap;
        form(a, t, mix(locus(PLACE[c], lastF), lastF, 0.5));
        form(t, t + 0.008, CON[c]); go('av', t, t + 0.008, 0.25 * L); go('an', t, t + 0.008, MURMUR * L);
        voiced = true; return;
      }
      if (c === 'L') { form(a, a + Math.min(0.06, 0.8 * d), VOW.EL); go('av', a, a + 0.04, 0.75 * L); voiced = true; return; }
      if (c === 'R') { form(a, a + Math.min(0.07, 0.85 * d), VOW.ER); go('av', a, a + 0.04, 0.9 * L); voiced = true; return; }
    };

    syl.forEach((s, i) => {
      const n = s.n, t0 = n.t0;
      // loudness: the beat's weight, and the note evened against what the vowel gives at this pitch
      const accent = n.long ? 1 : n.beat === 0 ? 0.97 : 0.9;
      const L = (n.v || 1) * accent * clamp(Math.pow(LOUD_REF / loud(n.hz, s.v1, who), 0.75), 0.45, 1.6);
      // pitch: a little slide from the note before; a phrase's first note comes up from just under
      const onDur = s.sOn * sum(s.on, ONSET);
      if (s.first) { go('f0', t0 - onDur - 0.05, t0 - onDur - 0.04, n.hz * Math.pow(2, -35 / 1200)); go('f0', t0 - 0.02, t0 + 0.05, n.hz); }
      else { const pv = syl[i - 1].n, g = Math.abs(n.m - pv.m) <= 2 ? 0.06 : 0.045; go('f0', t0 - 0.6 * g, t0 + 0.4 * g, n.hz); }
      // the consonants before the vowel, the last ending on the note
      let a = t0 - onDur, how = { tF: 0.03, tA: 0.03 };
      s.on.forEach((c, k) => {
        const b = a + s.sOn * ONSET[c], nc = s.on[k + 1], glide = nc && 'WYRL'.includes(nc);
        how = before(c, a, b, nc && CON[nc] ? CON[nc] : s.v1, L, s.on[k - 1] === 'S');
        if (glide && !voiced) how.tA = 0.02;
        a = b;
      });
      // the vowel
      const tv = how.tv === undefined ? t0 : how.tv, dur = s.vEnd - t0;
      if (how.tF1) { go('F1', tv, tv + how.tF1, s.v1[0]); go('Q1', tv, tv + how.tF1, qdb(s.v1[0], s.v1[3])); }
      form(tv, tv + how.tF, s.v1);
      if (!s.on.length && voiced) { go('av', t0 - 0.035, t0 - 0.008, 0.55 * L); how.tA = 0.02; }      // vowel on vowel: a dip to part them
      go('av', t0 - 0.006, t0 + how.tA, L); go('an', t0 - 0.006, t0 + 0.01, 0); go('ah', t0 - 0.006, t0 + 0.014, AIR * ASP * L);      // (a little breath stays in the tone)
      voiced = true;
      if (dur > 0.5) { go('av', t0 + 0.2 * dur, t0 + 0.55 * dur, 1.07 * L); go('av', t0 + 0.6 * dur, s.vEnd, 0.85 * L); }
      else if (dur > 0.2) go('av', t0 + 0.5 * dur, s.vEnd, 0.92 * L);
      if (DIPH[s.nuc]) { const gl = clamp(0.45 * dur, 0.05, 0.17); form(s.vEnd - gl, s.vEnd - 0.004, s.v2); }
      // vibrato comes in after the note has begun
      const held = (s.legato ? syl[i + 1].n.t0 : n.t1) - t0;
      if (held >= 0.4) { go('vib', t0 + 0.16, t0 + Math.min(0.5, 0.55 * held), held > 1 ? 1.2 * who.vib : who.vib); go('vib', t0 + held - 0.07, t0 + held - 0.01, 0); }
      go('ah', s.vEnd - 0.012, s.vEnd, 0);
      // the consonants after it
      a = s.vEnd;
      s.co.forEach((c) => { const b = a + s.sCo * CODA[c]; after(c, a, b, s.v2, L, !s.legato); a = b; });
      // the end of a phrase: the voice dies away, and falls a shade
      if (!s.legato) {
        if (voiced) { go('av', a, a + 0.07, 0); go('an', a, a + 0.07, 0); go('f0', a - 0.03, a + 0.07, n.hz * Math.pow(2, -20 / 1200)); }
        hiss(a + 0.03, a + 0.05, null, 0); go('ah', a + 0.03, a + 0.05, 0);
        voiced = false;
      }
      s.cEnd = a;
    });
    T.syl = syl.map((s) => ({ t0: s.n.t0, vEnd: s.vEnd, cEnd: s.cEnd, on: s.sOn * sum(s.on, ONSET), text: s.n.text, hz: s.n.hz, m: s.n.m, nuc: s.nuc, v1: s.v1, v2: s.v2 }));
    return T;
  }
  const singer = (who, notes) => ({ who, notes, tracks: sing(notes, who) });
  // a track's value at a time
  const at = (tr, t) => { let lo = 0, hi = tr.length - 1; if (t <= tr[0][0]) return tr[0][1]; if (t >= tr[hi][0]) return tr[hi][1]; while (hi - lo > 1) { const m = (lo + hi) >> 1; if (tr[m][0] <= t) lo = m; else hi = m; } const a = tr[lo], b = tr[hi]; return a[1] + (b[1] - a[1]) * (t - a[0]) / (b[0] - a[0]); };

  // ---------------------------------------------------------------------------------------------------------------
  // The band's instruments: FM voices as web/music.js makes them (ElMusic.fm; the clarinet is its clarinet with a
  // little vibrato). For each: [multiple of the note's frequency, the voice's settings].
  const band = (small) => ({
    // a tuba, with its octave: on a phone's small loudspeaker, which gives little below 180 Hz, the octave and the
    // twelfth carry the line
    tuba: small
      ? [[1, { ratio: 1, index: 1.6, index2: 1.0, iTau: 0.09, attack: 0.03, decay: 0.3, sustain: 0.7, release: 0.06, gain: 0.15 }],
         [2, { ratio: 1, index: 1.3, index2: 0.8, iTau: 0.07, attack: 0.025, decay: 0.25, sustain: 0.6, release: 0.05, gain: 0.26 }],
         [3, { ratio: 1, index: 0.5, attack: 0.025, decay: 0.2, sustain: 0.5, release: 0.05, gain: 0.1 }]]
      : [[1, { ratio: 1, index: 1.5, index2: 0.85, iTau: 0.09, attack: 0.03, decay: 0.3, sustain: 0.7, release: 0.06, gain: 0.3 }],
         [2, { ratio: 1, index: 0.9, index2: 0.5, iTau: 0.07, attack: 0.025, decay: 0.25, sustain: 0.55, release: 0.05, gain: 0.09 }]],
    banjo: [[1, { ratio: 1, index: 3.4, index2: 0.5, iTau: 0.04, attack: 0.002, pluck: true, decay: 0.1, gain: 0.1 }]],
    clar: [[1, { ratio: 2, index: 1.6, index2: 1.05, iTau: 0.07, attack: 0.03, release: 0.07, gain: 0.12, vib: 8, vibIn: 0.22, vibRate: 5.2 }]],
    // a trumpet; its mute is a filter after it
    trpt: [[1, { ratio: 1, index: 1.2, index2: 2.6, iTau: 0.03, attack: 0.025, release: 0.06, gain: 0.1, vib: 10, vibIn: 0.2, vibRate: 5.8 }]],
    block: [[1, { ratio: 2.41, index: 1.4, index2: 0.2, iTau: 0.012, attack: 0.001, pluck: true, decay: 0.028, gain: 0.1 }]],
  });
  const PAN = { tuba: 0, banjo: -0.25, clar: 0.3, trpt: -0.15, block: -0.2 };
  const MIX = { voice: 0.16, tuba: 0.65, banjo: 1.15, clar: 0.9, trpt: 1.0, block: 0.8, brush: 0.05 };

  // noise for breath, hiss and brushes; and the slow unsteadiness of a sung pitch (a few slow waves, 11 s round)
  const rng = (seed) => () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  function buffers(ctx) {
    const r = rng(1922), n = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate), d = n.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = r() * 2 - 1;
    const w = ctx.createBuffer(1, 1024, ctx.sampleRate), e = w.getChannelData(0);
    for (const [k, a] of [[3, 1], [7, 0.8], [13, 0.6], [23, 0.4], [41, 0.3]]) { const ph = r() * 6.283; for (let i = 0; i < 1024; i++) e[i] += a * Math.sin(2 * Math.PI * k * i / 1024 + ph); }
    return { noise: n, wander: w };
  }

  // ---------------------------------------------------------------------------------------------------------------
  // The tunes: 'title' is "Chicago", above. Another is added by its own file with tune(name, make): make(notation) is
  // called when the tune is first wanted and gives { level, bar (s), beats (to a bar: 4 if not said), long (beats: a note longer
  // than this ends a phrase; 2.5 if not said), loop (s), piece() }; piece() gives { band: the band's notes, as score() gives
  // them, singers: a list, or none, each made by singer(whose voice, the notes, as score() gives them; v: how loud, 1 if not said),
  // lead: the melody's notes, { t, d }, whoever has it }.
  const tunes = { title: { level: LEVEL, bar: 4 * BEAT, loop: LOOP, piece: score } };
  const notation = { TQ, BAR, ticks, midi, hz, parse, clock, singer, MAN, WOMAN, clearly };
  const tuneOf = (name) => { const T = tunes[name]; if (T && T.make) { Object.assign(T, T.make(notation)); T.make = null; } return T && T.piece ? T : null; };
  const place = {};                        // where each tune is to be taken up: seconds into it, the start of a bar

  // Phrases. A line of notes ({ t, d }, in order, going round every `loop` seconds) is broken where whoever plays or sings it
  // rests for half a beat or more, and after a long note. begins(k): does note k begin a phrase?
  // No playing of a tune begins on the end of one: whoever is in the middle of a phrase where it begins keeps silent until his
  // next (`after`), and a tune left in the middle of a phrase of its melody is taken up from the bar that phrase began in
  // (barOf). Until 0.3.6 the menus' tune began with the trumpet's last note of the round before, and "Chicago" taken up again
  // with the end of a word (the owner, 28 December 2026: "at the start of any song playing there's a stray note").
  const phrases = (line, loop, beat, long) => {
    const n = line.length, begins = (k) => { const b = line[k], a = line[(k + n - 1) % n], from = a.t + a.d - (k ? 0 : loop); return b.t - from > 0.5 * beat || a.d > long * beat; };
    return { starts: line.filter((e, k) => begins(k)).map((e) => e.t), after(t) { for (let k = 0; k < n; k++) if (line[k].t >= t - 1e-6 && begins(k)) return line[k].t; return loop; } };
  };
  function phrased(T) {                    // a tune's lines: its melody's, each melody instrument's and the singer's (worked out when first asked for)
    if (T.lines) return T.lines;
    const pc = T.piece(), by = (l) => phrases(l, T.loop, T.bar / (T.beats || 4), T.long || 2.5), L = { lead: by(pc.lead) };
    for (const i of ['clar', 'trpt']) { const l = pc.band.filter((e) => e.i === i); if (l.length) L[i] = by(l); }
    L.singers = (pc.singers || []).map((V) => by(V.notes.map((e) => ({ t: e.t0, d: e.t1 - e.t0 }))));
    return T.lines = L;
  }

  // ---------------------------------------------------------------------------------------------------------------
  // Playing. A deck is one phonograph (web/phonograph.js) from the needle's setting down to its stopping, and on it one
  // tune, or two while one fades into the other; everything made is kept, so that stopping can stop and disconnect all
  // of it.
  let deck = null;
  const opts = { voice: 1, solo: undefined, who: null, band: 1, direct: false, notes: null, whisper: false, only: null, phono: true, surface: 1, needle: true, clean: false, small: undefined };      // (for renders that measure: one part alone, or one singer of two, by number; whose voice says the test syllables; past the engine's compressor; test syllables; the pulses changed for noise, which shows the resonators' peaks exactly; one instrument of the band; without the phonograph, its surface or its needle, or with its filters alone; the tuba as on a phone or not)
  // with no phonograph (its file not loaded, or a render that wants none): straight through
  const plain = (ctx, dest) => {
    const g = ctx.createGain(); g.connect(dest);
    return { inp: g, LEAD: 0.12, start() {}, close() {}, free() { try { g.disconnect(); } catch (x) {} },
             shut(yes) { const now = ctx.currentTime; g.gain.cancelScheduledValues(now); g.gain.setTargetAtTime(yes ? 0 : 1, now, yes ? 0.05 : 0.08); },
             cut() { const now = ctx.currentTime; g.gain.cancelScheduledValues(now); g.gain.setValueAtTime(g.gain.value, now); g.gain.linearRampToValueAtTime(0, now + 0.03); } };
  };
  // what a panned instrument keeps when left and right are summed to the record's one channel
  const mid = (p) => (p ? 0.5 * (Math.cos((p + 1) * Math.PI / 4) + Math.sin((p + 1) * Math.PI / 4)) : 1);
  // a tune's loudness: straight lines on the audio clock, and remembered here so that a fade can be turned round at
  // any moment from where it has got to
  const levelAt = (S, t) => { const f = S.f; return t <= f.t0 ? f.v0 : t >= f.t1 ? f.v1 : f.v0 + (f.v1 - f.v0) * (t - f.t0) / (f.t1 - f.t0); };
  function ramp(S, v1, t0, t1) {
    const g = S.out.gain, now = S.ctx.currentTime, v0 = levelAt(S, now);
    t0 = Math.max(t0, now); t1 = Math.max(t1, t0 + 0.02);
    g.cancelScheduledValues(now); g.setValueAtTime(v0, now); if (t0 > now) g.setValueAtTime(v0, t0); g.linearRampToValueAtTime(v1, t1);
    S.f = { t0, t1, v0, v1 };
  }
  // where in its tune a playing is, in seconds from the top; and where it is taken up again: the start of the bar in which the
  // phrase of the melody that holds the place began, or of the bar before where it began with the bar (its first consonant
  // comes ahead of it)
  const where = (S, now) => { const t = Math.min(now - S.base, S.done), L = S.T.loop; return now <= S.t0 ? S.from : t - Math.floor(t / L) * L; };
  const barOf = (T, t) => { let p = 0; for (const b of phrased(T).lead.starts) if (b <= t + 1e-6) p = b; return Math.max(0, Math.floor((p - 0.2) / T.bar)) * T.bar; };

  // One tune begun on the deck D: `from` seconds into it, its first sound `lead` seconds from now, up to its level in
  // `rise` seconds.
  function open(D, name, T, from, lead, rise) {
    const ctx = D.ctx, S = { ctx, name, T, from, state: 'in', nodes: [], sources: [], live: [], idx: {}, peak: 0 };
    const mk = (n) => { S.nodes.push(n); return n; };
    const gain = (v) => { const g = mk(ctx.createGain()); g.gain.value = v; return g; };
    const biq = (type, f, q, g) => { const b = mk(ctx.createBiquadFilter()); b.type = type; b.frequency.value = f; if (q !== undefined) b.Q.value = q; if (g !== undefined) b.gain.value = g; return b; };
    const src = (n, when) => { S.sources.push(n); n.start(when || 0); return n; };
    // (a record has one channel: on the phonograph nothing is placed between left and right, and each instrument is as
    // loud as it was with the two summed)
    const pan = (v, to) => { if (D.mono || !ctx.createStereoPanner || !v) return to; const p = mk(ctx.createStereoPanner()); p.pan.value = v; p.connect(to); return p; };
    const side = (v) => (D.mono ? mid(v) : 1);
    // out: the level and the fades; before it a high-pass, since an FM voice whose two sines are at one frequency has a
    // steady push in it that follows the note's loudness (nothing to hear, but it would count against the peak)
    S.out = gain(0); S.out.connect(D.phono.inp);
    const hp = biq('highpass', 38, -3); hp.connect(S.out);
    const bandBus = gain(opts.band); bandBus.connect(hp);
    const buf = buffers(ctx);
    const noise = mk(ctx.createBufferSource()); noise.buffer = buf.noise; noise.loop = true; src(noise);
    const pc = T.piece(), lines = phrased(T);

    // the singers, where the tune has any: each a chain of his or her own
    S.singers = (pc.singers || []).map((V, nth) => {
      const { VOW, F45 } = V.who, full = MIX.voice * opts.voice * (opts.solo === undefined || opts.solo === nth ? 1 : 0), voiceBus = gain(full); voiceBus.connect(hp);
      const g = glottis(V.who), P = {};
      const voice = mk(ctx.createOscillator()); voice.setPeriodicWave(ctx.createPeriodicWave(g.re, g.im)); P.f0 = voice.frequency;
      const vib = mk(ctx.createOscillator()); vib.frequency.value = V.who.vibRate; const vibG = gain(0); vib.connect(vibG); vibG.connect(voice.detune); P.vib = vibG.gain;
      const wander = mk(ctx.createBufferSource()); wander.buffer = buf.wander; wander.loop = true; wander.playbackRate.value = 1024 / (ctx.sampleRate * V.who.turn);
      const wanderG = gain(5); wander.connect(wanderG); wanderG.connect(voice.detune);
      const av = gain(0), ah = gain(0), an = gain(0); P.av = av.gain; P.ah = ah.gain; P.an = an.gain;
      const breath = biq('highpass', 900, -3); noise.connect(breath); breath.connect(ah); (opts.whisper ? noise : voice).connect(av);
      let prev = null;
      for (let k = 0; k < 5; k++) {
        const r = biq('lowpass', k < 3 ? VOW.AX[k] : F45[k - 3][0], k < 3 ? qdb(VOW.AX[k], VOW.AX[k + 3]) : qdb(F45[k - 3][0], F45[k - 3][1]));
        if (k < 3) { P['F' + (k + 1)] = r.frequency; P['Q' + (k + 1)] = r.Q; }
        if (prev) prev.connect(r); else { av.connect(r); ah.connect(r); }
        prev = r;
      }
      // The formants above the fifth are not made, but a real tract has them, and together they lift what is below them:
      // by about 1 dB at 1 kHz, 6 at 2.3 kHz and 11 at 3 kHz for a tract 17.5 cm long (the "higher-pole correction" of
      // Fant's theory, worked out here from formants at 5.5, 6.5, 7.5 kHz and on). A shelf stands in for it.
      const upper = biq('highshelf', 2600 * V.who.size, undefined, 12); prev.connect(upper); upper.connect(voiceBus);
      const hum = biq('lowpass', 300, 2); voice.connect(hum); hum.connect(an); an.connect(voiceBus);
      for (const k of BANDS) {
        const gk = gain(0); P['a' + k] = gk.gain;
        const f = k === 'b' ? biq('lowpass', 7000, -3) : biq('bandpass', BAND_HZ[k][0], BAND_HZ[k][1]);
        noise.connect(f); f.connect(gk); gk.connect(voiceBus);
      }
      src(voice); src(vib); src(wander);
      return { P, tracks: V.tracks, bus: voiceBus.gain, full, line: lines.singers[nth], idx: {}, loop: {} };
    });

    // the band: each instrument's notes into its own place between left and right
    const specs = band(D.small); S.inst = {};
    for (const i in specs) {
      const inp = gain((opts.only && opts.only !== i ? 0 : MIX[i]) * side(PAN[i])), to = pan(PAN[i], bandBus); S.inst[i] = { to: inp, voices: specs[i] };
      if (i !== 'trpt') { inp.connect(to); continue; }
      // the trumpet's mute: thin and nasal
      const a = biq('highpass', 650, -3), b = biq('peaking', 1700, 1.4, 9), c = biq('lowpass', 4200, -3);
      inp.connect(a); a.connect(b); b.connect(c); c.connect(to);
    }
    const brushF = biq('bandpass', 3400, 0.8), brushG = gain(0); noise.connect(brushF); brushF.connect(brushG); brushG.connect(pan(0.15, bandBus)); S.brush = brushG.gain; S.brushMix = MIX.brush * side(0.15);

    // where it begins
    const now = ctx.currentTime;
    S.pc = pc; S.t0 = now + lead; S.base = S.t0 - from; S.done = from; S.loop = Math.floor(from / T.loop);
    for (const V of S.singers) for (const name of TRACKS) { const tr = V.tracks[name]; let k = 0; while (k < tr.length && tr[k][0] <= from) k++; V.idx[name] = k; V.loop[name] = 0; V.P[name].setValueAtTime(at(tr, from), now); }
    { let k = 0; while (k < pc.band.length && pc.band[k].t < from) k++; S.idx.band = k; }
    S.hush = {}; for (const i of ['clar', 'trpt']) S.hush[i] = lines[i] ? lines[i].after(from) : 0;
    for (const V of S.singers) {             // (let through a little before the note: its first consonant)
      const t = V.line.after(from) - 0.15, g = V.bus;
      V.waits = () => { const at = ctx.currentTime; if (S.done >= t) return; g.cancelScheduledValues(at); g.setValueAtTime(0, at); g.setValueAtTime(V.full, S.base + t); };
      V.waits();
    }
    S.bandLoop = 0;
    S.f = { t0: now, t1: now, v0: 0, v1: 0 }; S.out.gain.setValueAtTime(0, now); ramp(S, T.level, S.t0, S.t0 + rise);
    return S;
  }
  // set everything due before `to` (seconds into the playing, all rounds counted)
  function fill(S, to) {
    const ctx = S.ctx, now = ctx.currentTime, pc = S.pc, L = S.T.loop;
    for (const V of S.singers) for (const name of TRACKS) {
      const tr = V.tracks[name], p = V.P[name];
      for (;;) {
        if (V.idx[name] >= tr.length) { V.idx[name] = 0; V.loop[name]++; }
        const e = tr[V.idx[name]], t = V.loop[name] * L + e[0];
        if (t >= to) break;
        p.linearRampToValueAtTime(e[1], S.base + t); V.idx[name]++;
      }
    }
    for (; pc.band.length;) {
      if (S.idx.band >= pc.band.length) { S.idx.band = 0; S.bandLoop++; }
      const e = pc.band[S.idx.band], t = S.bandLoop * L + e.t;
      if (t >= to) break;
      S.idx.band++;
      if (S.bandLoop === 0 && e.t < S.hush[e.i] - 1e-6) continue;
      const when = Math.max(S.base + t, now);
      if (e.i === 'brush') { S.brush.setValueAtTime(0, when); S.brush.linearRampToValueAtTime(opts.only ? 0 : S.brushMix * e.v, when + 0.004); S.brush.setTargetAtTime(0, when + 0.004, 0.03); continue; }
      const inst = S.inst[e.i], f = hz(e.m);
      for (const [mul, o] of inst.voices) S.live.push(window.ElMusic.fm(ctx, inst.to, f * mul, when, e.d, e.v === 1 ? o : Object.assign({}, o, { gain: o.gain * e.v })));
    }
    S.done = to; S.loop = Math.floor(to / L);
  }
  // every source of a playing told to stop at `when`, on the audio clock; and every node of it disconnected
  function halt(S, when) {
    const h = (n) => { try { n.stop(when); } catch (x) {} };
    for (const n of S.sources) h(n);
    for (const v of S.live) if (v.stop > when) { h(v.car); h(v.mod); if (v.lfo) h(v.lfo); }
  }
  function free(S) {
    if (S.freed) return;
    for (const v of S.live) for (const n of [v.car, v.mod, v.dev, v.amp, v.lfo]) if (n) { try { n.disconnect(); } catch (x) {} }
    for (const n of S.nodes) { try { n.disconnect(); } catch (x) {} }
    S.live = []; S.nodes = []; S.sources = []; S.singers = []; S.inst = {}; S.freed = true;
  }
  // the timer's step: everything due up to AHEAD seconds from now, for each tune on the deck
  function tick(D) {
    const ctx = D.ctx, now = ctx.currentTime;
    if (D.ending) return;
    // a tune that has faded right out under the other is put away, its place kept: the start of the bar at which its
    // fading began
    for (const k in D.S) { const S = D.S[k]; if (S.state === 'out' && now >= S.f.t1 + 0.05) { place[k] = barOf(S.T, S.left); halt(S, now); free(S); delete D.S[k]; } }
    const hidden = typeof document !== 'undefined' && document.hidden && !D.offline;
    if (hidden) { if (!D.hidden) { D.hidden = true; D.phono.shut(true); } return; }      // a page out of sight is silent, as the simulator's is
    for (const k in D.S) {
      const S = D.S[k];
      // The timer was held up, or the page was out of sight with the audio's clock running on: take it up again from where
      // it stood. (Where the page suspends the audio while it is out of sight, the clock stood still and what was set
      // is still to come: nothing to take up.)
      if (now > S.t0 && now > S.base + S.done + 0.02) {
        S.base = now + 0.1 - S.done;
        for (const V of S.singers) { for (const name of TRACKS) { const p = V.P[name]; p.cancelScheduledValues(now); p.setValueAtTime(at(V.tracks[name], S.done - S.loop * S.T.loop), now); } V.waits(); }
      }
      fill(S, now + AHEAD - S.base);
      if (S.live.length) S.live = S.live.filter((v) => v.stop > now);      // (a note that has ended has disconnected itself: ElMusic.fm)
      S.peak = Math.max(S.peak, S.nodes.length + S.live.reduce((a, v) => a + (v.lfo ? 6 : 4), 0));
    }
    if (D.hidden) { D.hidden = false; D.phono.shut(false); }
  }

  // The tune wanted now (see the head of this file). `o`: the seconds of the fade where `name` is null.
  function play(name, o) {
    if (name == null) { stop(o); return false; }
    const E = window.ElSound; if (!E || !window.ElMusic) return false;
    let T = tuneOf(name); if (!T) { name = 'title'; T = tuneOf(name); }      // (a tune whose file is not there: the title's)
    E.start(); const ctx = E.ctx; if (!ctx) return false;
    const offline = typeof ctx.startRendering === 'function';
    if (ctx.state === 'suspended' && !offline) { try { const p = ctx.resume(); if (p && p.catch) p.catch(() => {}); } catch (x) {} }
    // An iPhone's silent switch mutes a page unless it asks to play as media does: web/electroliner.js asks at load; this
    // asks the same, in case the music is started before that has run (it changes nothing if it has).
    try { if (navigator.audioSession && navigator.audioSession.type !== 'playback') navigator.audioSession.type = 'playback'; } catch (x) {}
    let D = deck;
    if (D && !D.ending) {
      if (D.want === name) return true;                  // playing already
      // The other tune is playing: it fades out, still played, and this one fades in. Each is where the other is not: a
      // fade turned round part of the way goes back from where it had got to, in the time that takes.
      const now = ctx.currentTime, old = D.S[D.want]; let lead = 0.12, rise = CROSS;
      D.want = name;
      if (old && now < old.t0 - 0.05) { lead = old.t0 - now; rise = 0.1; halt(old, now); free(old); delete D.S[old.name]; }      // (the needle only just down and the first not begun: this one in its place)
      else if (old) { old.state = 'out'; old.left = where(old, now); ramp(old, 0, now, now + CROSS * levelAt(old, now) / old.T.level); }
      const S = D.S[name];
      if (S) { S.state = 'in'; ramp(S, T.level, now, now + CROSS * (1 - levelAt(S, now) / T.level)); }
      else D.S[name] = open(D, name, T, place[name] || 0, lead, rise);
      tick(D);
      return true;
    }
    if (!E.isOn()) return false;                         // the sound is switched off: nothing is made
    if (D && !D.freed) { clearTimeout(D.freeTimer); D.phono.cut(); D.ending = Math.min(D.ending, ctx.currentTime + 0.04); D.freeTimer = setTimeout(D.free, 60); }      // one still fading after a stop: gone in a moment, so that there are never two for longer
    // nothing playing: a phonograph, the needle set down if the tune is at its top, and the tune from where it was left
    D = deck = { ctx, S: {}, want: name, ending: 0, hidden: false, offline, freed: false };
    const real = opts.phono !== false && !!window.ElPhonograph, dest = opts.direct || !E.music ? ctx.destination : E.music;
    D.phono = real ? window.ElPhonograph.open(ctx, dest, { surface: opts.surface, clean: opts.clean }) : plain(ctx, dest);
    D.mono = real;
    // (the tuba: through a phonograph's horn, as through a phone's small loudspeaker, its octave and twelfth carry it)
    D.small = real; if (!real) { try { D.small = matchMedia('(pointer: coarse)').matches; } catch (x) {} }
    if (opts.small !== undefined) D.small = opts.small;
    const from = place[name] || 0, down = real && from === 0 && opts.needle !== false;
    D.phono.start(down);
    D.S[name] = open(D, name, T, from, down ? D.phono.LEAD : 0.12, down ? 0.1 : 0.3);
    if (!offline) D.timer = setInterval(() => tick(D), EVERY * 1000);
    tick(D);
    return true;
  }
  // Stop: whatever is on the deck fades out in `fade` seconds, the record's surface with it. All that is to sound
  // during the fade is set now, and every source is told now to stop at the fade's end: both on the audio clock, so that
  // the fade is whole and the stopping happens though the page be busy loading the simulator. After the end every node
  // is disconnected. Each tune's place is kept.
  function stop(fade) {
    const D = deck; if (!D || D.ending) return;
    fade = Math.max(0.02, fade === undefined || fade === null ? 0.3 : +fade || 0);
    const ctx = D.ctx, now = ctx.currentTime, when = now + fade;
    if (D.timer) { clearInterval(D.timer); D.timer = 0; }
    D.ending = when; D.want = null;
    for (const k in D.S) {
      const S = D.S[k];
      place[k] = barOf(S.T, S.state === 'out' ? S.left : where(S, now));
      if (!D.hidden && now <= S.base + S.done + 0.02) fill(S, when - S.base);
      ramp(S, 0, now, S.state === 'out' ? Math.min(when, Math.max(S.f.t1, now + 0.02)) : when);
      halt(S, when);
    }
    D.phono.close(when);
    D.free = () => { if (D.freed) return; D.freed = true; for (const k in D.S) free(D.S[k]); D.phono.free(); };
    if (D.offline) return;
    D.freeTimer = setTimeout(D.free, fade * 1000 + 80);
    // ... and looked for at every picture too: a timer can come late when the page has been busy for seconds (the
    // simulator being started), and the simulator's first picture, which opens its own sound, must find nothing of this
    // left. This was asked for before the simulator asks for its first picture, so it is answered first.
    if (typeof requestAnimationFrame === 'function') { const look = () => { if (D.freed) return; if (ctx.currentTime >= D.ending) { clearTimeout(D.freeTimer); D.free(); } else requestAnimationFrame(look); }; requestAnimationFrame(look); }
  }
  return { play, stop, start: () => play('title'), tune(name, make) { tunes[name] = { make }; },
           get playing() { return !!deck && !deck.ending; }, get now() { return deck && !deck.ending ? deck.want : null; },
           // (for the renders and the checks: tools/render_sound.js's way, a step of the timer by hand)
           _tick() { if (deck) tick(deck); }, _opts: opts, _score: score, _tune: tuneOf, _deck: () => deck, _place: place, _loop: LOOP };
})();
