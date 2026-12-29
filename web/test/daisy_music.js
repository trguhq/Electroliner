// The title screen's other song: "Daisy Bell", the bicycle built for two, words and music by Harry Dacre, published in
// 1892 by T. B. Harms & Co., New York, and Francis, Day & Hunter, London: in the public domain (docs/DATA.md, "The title
// screen's other song", has the sources). The chorus's tune, words and harmony are transcribed below from the print of
// 1892 and from nothing later; the arrangement is made here, for the band of web/title_music.js, which plays it
// (titleMusic.play('daisy')), and so are the two who sing it. Nothing is a recording. The page plays it in place of
// "Chicago" once the version on the title screen has been clicked (web/electroliner.js, titleTune).
// It needs web/title_music.js loaded first: that file has the notation's reader, the instruments, the singers and the player.
'use strict';
if (window.titleMusic) window.titleMusic.tune('daisy', (N) => {
  const BPM = 176, BEAT = 60 / BPM;        // a waltz, a bar to a second and a fiftieth (ASSUMED: the print says "Tempo di Valse", and of the chorus "A little faster")
  const KEY = -2;                          // everything below is written in the print's key, G, and played this many semitones from it: in F, "Chicago"'s own key
  const LEVEL = 0.15;                      // the whole of it: as loud as "Chicago" sung (the levels: docs/DATA.md)
  const { TQ, parse, midi, hz, singer, MAN, WOMAN, clearly } = N, BAR = 3 * TQ, tsec = N.clock(BEAT, 0.5);

  // ---------------------------------------------------------------------------------------------------------------
  // The chorus as printed. "Daisy Bell", "Song", "Written and Composed by Harry Dacre", T. B. Harms & Co., 18 East 22nd
  // St., New York, and Francis, Day & Hunter, 195 Oxford Street, London; "Copyright, MDCCCXCII, by T. B. Harms & Co."
  // Read from the scans of the copy in the University of Wisconsin-Madison's libraries (digital.library.wisc.edu/
  // 1711.dl/N22C7MP6ACVCM8H). Key of G and three beats to a bar, as printed; the bars are the print's, 1 to 32.
  // Each note: pitch as printed in the treble clef (a man sings it an octave lower) / length / the syllable under it /
  // how it is sung, in the sounds of web/title_music.js. Lengths: h q e half, quarter, eighth; h. dotted; a + is a tie as
  // printed. r is a rest, - the rest of a note tied over the bar line. The print's words are sung, not today's: "you'll
  // look sweet", a stop, "on the seat", a stop. On "mar-" the print has two small notes besides, a turn of A, B, A
  // for whoever likes it: the voices sing the plain note, the band plays the turn, as the print's piano does.
  // As in singing, a consonant between two vowels goes with the second ("I can-ta-ffor-da carriage").
  const CHORUS = [
    'D5/h./Dai-/D.EY',
    'B4/h./sy,/Z.IY',
    'G4/h./Dai-/D.EY',
    'D4/h/sy,/Z.IY r/q',
    'E4/q/Give/G.IH.V F#4/q/me/M.IY G4/q/your/Y.AO.R',
    'E4/h/an-/AE.N G4/q/swer,/S.ER',
    'D4/h.+h/do!/D.UW',
    '-/h r/q',
    "A4/h./I'm/AY.M",
    'D5/h./half/HH.AE.F',
    'B4/h./cra-/K.R.EY',
    'G4/h/zy,/Z.IY r/q',
    'E4/q/All/AO.L F#4/q/for/F.AO.R G4/q/the/DH.AX',
    'A4/h/love/L.AH.V B4/q/of/AX.V',
    'A4/h.+q/you!/Y.UW',
    '-/q r/q B4/q/It/IH.T',
    "C5/q/won't/W.OW.N.T B4/q/be/B.IY A4/q/a/AX",
    'D5/h/styl-/S.T.AY B4/q/ish/L.IH.SH',
    'A4/q/mar-/M.EH G4/h+h/riage,/R.IH.JH',
    '-/h A4/q/I/AY',
    "B4/h/can't/K.AE.N G4/q/af-/T.AX",
    'E4/h/ford/F.AO.R G4/q/a/D.AX',
    'E4/q/car-/K.EH D4/h+q/riage,/R.IH.JH',
    '-/q r/q D4/q/But/B.AH.T',
    "G4/h/you'll/Y.UW.L B4/q/look/L.UH.K",
    'A4/q/sweet/S.W.IY.T r/h',
    'G4/h/On/AA.N B4/q/the/DH.AX',
    'A4/q/seat/S.IY.T r/q B4/e/Of/AX.V C5/e/a/AX',
    'D5/q/bi-/B.AY B4/q/cy-/S.IH G4/q/cle/K.AX.L',
    'A4/h/built/B.IH.L.T D4/q/for/F.AO.R',
    'G4/h.+q/two!/T.UW',
    '-/q r/h',
  ];
  // The harmony, a chord to a bar, and the bass, a note to a beat: the print's piano has them (no chord is named there;
  // in 1 to 4 its bass goes down under the tune, a tenth below it at first; at 26 and 28 all stop after the first beat).
  const CHORDS = ('G G G G  C C G G  D7 D7 G Em  A7 A7 D D  D7 D7 G G  Em C G D7  G D7 G D7  G D7 G G').split(/ +/);
  const BASS = ['G3', 'D3', 'B2', 'G2', 'C3', 'C3', 'G2 D3 B2', 'G2', 'F#3', 'D3', 'G3', 'E3', 'A2', 'A2', 'D3', 'D3',
                'F#3', 'D3', 'G3', 'G3', 'E3', 'C3', 'G2', 'F#2', 'G2', 'D3', 'G2', 'D3', 'G2', 'D2', 'G3 D3 B2', 'G2'];
  const STOPS = [26, 28];

  // ---------------------------------------------------------------------------------------------------------------
  // The arrangement (made here; nothing in it is from a recording or a later edition), for the band of "Chicago": a tuba on
  // the first beat, a banjo's chords on the second and third with the brushes, a clarinet and a muted trumpet.
  //   bars 1-4     an introduction: the chorus's last line, "a bicycle built for two"; the band stops and leaves the singer's
  //                first note alone. Coming round again it answers the two singers with their own last line.
  //   bars 5-36    the chorus, the man alone; the clarinet and the trumpet answer where he holds a note
  //   bars 37-68   the chorus by the band: the trumpet has the tune and the clarinet goes round and round above it like a
  //                wheel; from "It won't be" the clarinet has it, the trumpet under it; the last line both, in thirds
  //   bars 69-100  the chorus by two: the woman has the tune, at the print's own pitch, and the man goes under it
  const VOICING = { G: [59, 62, 67], C: [60, 64, 67], D7: [60, 62, 66], D: [57, 62, 66], Em: [59, 64, 67], A7: [61, 64, 67] };      // the banjo's chords
  // what the man sings under her, note for note (a bar to a string): thirds and sixths, and a fourth or a fifth where the
  // chord wants it; one note of discord, the F sharp under the C of "won't", which goes where it should
  const UNDER = [
    'G4', 'D4', 'B3', 'B3', 'C4 D4 E4', 'C4 E4', 'B3', '',
    'F#4', 'F#4', 'G4', 'E4', 'C#4 D4 E4', 'E4 G4', 'F#4', 'G4',
    'F#4 G4 F#4', 'F#4 D4', 'C4 B3', 'F#4', 'G4 E4', 'C4 E4', 'C4 B3', 'A3',
    'B3 D4', 'C4', 'B3 D4', 'C4 D4 E4', 'G4 D4 B3', 'C4 A3', 'B3', ''].map((s) => s.split(' '));
  // the introduction: the trumpet's tune and the clarinet a third above it, then a run up to the singer's note
  const INTRO_TRPT = ['D5/q B4/q G4/q', 'A4/h D4/q', 'G4/h.', ''], INTRO_CLAR = ['G5/q D5/q B4/q', 'C5/h F#4/q', 'B4/h.', 'A4/e B4/e C5/q'];
  // the answers in the two sung choruses, by bar of the chorus
  const CLAR_SUNG = { 7: 'r/q D5/e G5/e B5/e G5/e', 8: 'D5/h', 15: 'r/q F#5/e A5/e D6/e A5/e', 16: 'F#5/q', 23: 'r/h B4/e D5/e', 24: 'F#5/q', 31: 'r/q B4/e D5/e G5/e B5/e', 32: 'G5/q' };
  const TRPT_SUNG = { 7: 'r/h G4/q', 8: 'B4/h', 19: 'r/h B4/e D5/e', 20: 'G5/q' };
  // the band's chorus: the clarinet's wheel, eighth notes six to a bar; what each has after it
  const WHEEL = ['G5 B5 D6 B5 G5 D5', 'G5 B5 D6 B5 G5 D5', 'D5 G5 B5 G5 D5 B4', 'D5 G5 B5 G5 D5 B4', 'E5 G5 C6 G5 E5 C5', 'E5 G5 C6 G5 E5 C5', 'D5 G5 B5 G5 D5 B4', 'D5 G5 B5 D6 B5 G5',
                 'F#5 A5 C6 A5 F#5 D5', 'F#5 A5 C6 A5 F#5 D5', 'G5 B5 D6 B5 G5 D5', 'E5 G5 B5 G5 E5 B4', 'E5 G5 A5 G5 E5 C#5', 'E5 G5 A5 G5 E5 C#5', 'F#5 A5 D6 A5 F#5 D5'];
  const TURN = { 19: 'A4/t B4/t A4/t G4/h+h' };      // (the print's turn)
  const OVER = ['B4/h D5/q', 'C5/q', 'B4/h D5/q', 'C5/q r/q D5/e E5/e', 'G5/q D5/q B4/q', 'C5/h F#4/q', 'B4/h.+q'];      // the clarinet over the last line
  const LEAD = { clar: 1.12, trpt: 0.8 };  // how loud each plays the tune (web/menu_music.js)
  const ALONE = 1.12, SHE = 0.72, HE = 0.6;      // how loud the man sings alone, and each of the two together (she has the tune): set so that both choruses are about as loud as "Chicago" sung
  const INTRO = 4, BARS = INTRO + 3 * 32, LOOP = BARS * 3 * BEAT;

  let made = null;
  function piece() {
    if (made) return made;
    const band = [], lead = [];
    const note = (i, p, d, m, v, art) => band.push({ t: tsec(p), d: Math.max(0.05, (tsec(p + d) - tsec(p)) * art), m: m + KEY, i, v });
    // a line's notes: the short ones joined, a long one let go a little before its end
    const line = (i, bar, str, v, up, tune) => { for (const e of parse(str, bar * BAR)) { note(i, e.p, e.d, e.m + (up || 0), v, e.d >= 2 * TQ ? 0.9 : e.d >= TQ ? 0.92 : 0.97); if (tune) lead.push({ t: tsec(e.p), d: tsec(e.p + e.d) - tsec(e.p) }); } };
    const lines = (i, bar0, obj, v) => { for (const k in obj) line(i, bar0 + (+k) - 1, obj[k], v); };
    // the tuba and the banjo, and the brushes with it; stop: nothing after the first beat, on which all play
    const oompah = (bar, chord, bass, v, stop) => {
      const p = bar * BAR, bs = bass.split(' ');
      bs.forEach((x, j) => note('tuba', p + j * TQ, stop ? 0.6 * TQ : bs.length > 1 ? TQ : 2 * TQ, midi(x), j ? 0.8 : 1, 0.95));
      for (const j of stop ? [0] : [1, 2]) {
        VOICING[chord].forEach((m, n) => band.push({ t: tsec(p + j * TQ) + 0.009 * n, d: 0.1, m: m + KEY, i: 'banjo', v: v * (j === 2 ? 0.85 : 1) }));
        band.push({ t: tsec(p + j * TQ), i: 'brush', v: v * (j === 2 ? 0.75 : 1) });
      }
    };
    const rhythm = (bar0, v) => CHORDS.forEach((c, k) => oompah(bar0 + k, c, BASS[k], v, STOPS.includes(k + 1)));

    // the introduction
    ['G', 'D7', 'G'].forEach((c, k) => oompah(k, c, ['G2', 'D3', 'G3 D3 B2'][k], 0.9));
    oompah(3, 'D7', 'D3', 0.9, true);
    INTRO_TRPT.forEach((s, k) => line('trpt', k, s, LEAD.trpt, 0, true)); INTRO_CLAR.forEach((s, k) => line('clar', k, s, 0.75));
    // the chorus, the man alone
    rhythm(INTRO, 0.6); lines('clar', INTRO, CLAR_SUNG, 0.7); lines('trpt', INTRO, TRPT_SUNG, 0.6);
    // the chorus by the band
    const own = INTRO + 32;
    rhythm(own, 0.9);
    CHORUS.forEach((b, k) => { const bar = k + 1, high = bar >= 16 && bar <= 23, i = high ? 'clar' : 'trpt'; line(i, own + k, TURN[bar] || b, LEAD[i], high ? 12 : 0, true); });      // (from "It" to "carriage")
    WHEEL.forEach((s, k) => line('clar', own + k, s.split(' ').map((n) => n + '/e').join(' '), 0.5));
    OVER.forEach((s, k) => line('clar', own + 24 + k, s, 0.7));
    // the chorus by two
    const two = own + 32;
    rhythm(two, 0.65); lines('clar', two, CLAR_SUNG, 0.75); lines('trpt', two, TRPT_SUNG, 0.65);
    band.sort((a, b) => a.t - b.t);

    // who sings what: pitch(e, k, j), for the note e, the j-th of the chorus's bar k
    const sung = (bar0, v, pitch) => CHORUS.flatMap((b, k) => parse(b, (bar0 + k) * BAR).map((e, j) => {
      const m = pitch(e, k, j) + KEY;
      return { t0: tsec(e.p), t1: tsec(e.p + e.d), hz: hz(m), m, v, ph: e.ph, text: e.text, beat: (e.p % BAR) / TQ, long: e.d >= 2 * TQ };
    }));
    const man = sung(INTRO, ALONE, (e) => e.m - 12).concat(sung(two, HE, (e, k, j) => midi(UNDER[k][j]))), woman = sung(two, SHE, (e) => e.m);
    for (const e of man.filter((e) => e.t0 < tsec(own * BAR)).concat(woman)) lead.push({ t: e.t0, d: e.t1 - e.t0 });
    lead.sort((a, b) => a.t - b.t);
    made = { band, singers: [singer(clearly(MAN), man), singer(clearly(WOMAN), woman)], lead };
    return made;
  }
  return { level: LEVEL, bar: 3 * BEAT, beats: 3, long: 3.5, loop: LOOP, piece };      // (long: beats; a note longer than a bar ends a phrase)
});
