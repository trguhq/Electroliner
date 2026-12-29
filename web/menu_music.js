// The menus' tune: "It Had to Be You", music by Isham Jones, lyric by Gus Kahn, published in 1924 by Jerome H.
// Remick & Co., New York and Detroit: in the public domain in the United States (docs/DATA.md, "The menus' tune", has
// the sources, and where the music is not free until 1 January 2027). Jones's dance orchestra was then at the College
// Inn of Chicago's Hotel Sherman, and recorded the tune that year. The chorus's tune and harmony are transcribed below
// from the 1924 print and from nothing later; the arrangement is made here, for the band of web/title_music.js, which
// plays it (titleMusic.play('menu')). It is played, never sung. Nothing is a recording.
// It needs web/title_music.js loaded first: that file has the notation's reader, the instruments and the player.
'use strict';
if (window.titleMusic) window.titleMusic.tune('menu', (N) => {
  const BPM = 132, BEAT = 60 / BPM;        // a fox-trot in two, unhurried: 66 half notes a minute (ASSUMED: the print says "Moderato")
  const SWING = 0.6;                       // where in its beat an off-beat eighth falls (ASSUMED)
  const LEVEL = 0.087;                     // the whole of it: three quarters of the 0.116 it had, which was about 3 dB under "Chicago" as heard; so about 5.5 dB under it now (the owner, 23 December 2026: "lower the volume of the idle music by 1/4th"; the levels: docs/DATA.md)
  const { BAR, TQ, parse, midi } = N, tsec = N.clock(BEAT, SWING);

  // ---------------------------------------------------------------------------------------------------------------
  // The chorus as printed. "It Had to Be You", "Song", "Lyric by Gus Kahn, Music by Isham Jones", Jerome H. Remick &
  // Co., New York - Detroit; "Copyright MCMXXIV by Jerome H. Remick & Co., New York & Detroit"; plate "703-4". Read
  // from the scans of the copy in York University's John Arpin Sheet Music Collection (JAC005593,
  // hdl.handle.net/10315/27267). Key of G and cut time, as printed; the bars are the print's, 1 to 32, the last being
  // its first ending, whose notes are the pick-up of the chorus's beginning.
  // Each note: pitch as printed in the treble clef / length / the syllable under it. Lengths: w h q e whole, half,
  // quarter, eighth; h. q. dotted; a + is a tie as printed. r is a rest, - the rest of a note tied over the bar line.
  const CHORUS = [
    '-/w',
    '-/q F#4/q/It G4/e/had F#4/e/to G4/e/be G#4/e+w+q/you',
    '-/w',
    "-/q G#4/q/I A4/e/wan- G#4/e/der'd A4/e/a- B4/e+q./round",
    '-/q. G4/e/And A4/e/fin- G#4/e/al- A4/e/ly B4/e+q./found',
    '-/q. G4/e/The A4/e/some- G#4/e/bod- A4/e/y B4/e+w+q/who',
    '-/w',
    '-/q A4/q/Could B4/e/make A4/e/me B4/e/be D5/e+w+q/true',
    '-/w',
    '-/q B4/q/could A4/e/make B4/e/me A4/e/be G4/e+w+q/blue',
    '-/w',
    '-/q G4/q/And G4/e/e- F#4/e/ven G4/e/be A4/e+h/glad',
    '-/h G4/e/Just F#4/e/to G4/e/be A4/e+h/sad',
    '-/h B4/e/Think- E5/e/ing B4/e/of A4/e+w+q/you',
    '-/w',
    "-/q D4/q/Some E4/e/oth- D4/e/ers E4/e/I've F#4/e+w+q/seen",
    '-/w',
    '-/q F#4/q/Might G4/e/nev- F#4/e/er G4/e/be G#4/e+w+q/mean',
    '-/w',
    '-/q G#4/q/Might A4/e/nev- G#4/e/er A4/e/be B4/e+q./cross',
    '-/q. G4/e/Or A4/e/try G#4/e/to A4/e/be B4/e+q./boss',
    "-/q. G4/e/But A4/e/they G#4/e/would- A4/e/n't B4/e+w+q/do",
    '-/w',
    '-/q B4/q/For B4/e/no- C5/e/bod- D5/e/y E5/e+h/else',
    '-/h E4/e/Gave F#4/e/me G4/e/a A4/e+h/thrill',
    '-/h A4/e/with B4/e/all C5/e/your D5/e+h/faults',
    '-/h A4/e/I B4/e/love A4/e/you G4/e+q/still',
    '-/q F#4/q/It E4/e/had D4/e/to E4/e/be F#4/e+h/you',
    '-/h E4/e/Won- D4/e/der- E4/e/ful F#4/e+h/you',
    '-/h B4/e/Had D5/e/to B4/e/be G4/e+h./you',
    '-/h. r/q',
    'r/q D4/q/It E4/e/had D4/e/to E4/e/be F#4/e+w+q/you',
  ];
  // The harmony, a chord to each quarter note. The print names no chords: it draws them as the fingering of a ukulele
  // tuned A D F# B, over the voice; each was read from its diagram and checked against the piano part under it. (The
  // print's A#dim is its piano's B flat diminished; F#dim, under "thrill", the piano's F sharp, A, C and E flat.)
  const CHORDS = [
    'G G G G', 'G G G G', 'E7 E7 E7 E7', 'E7 E7 E7 E7', 'A7 A7 A7 A7', 'A7 A7 A7 A7', 'A7 A7 A7 A7', 'A7 A7 A7 A7',
    'D7 D7 D7 D7', 'D7 D7 B7 B7', 'Em Em Em Em', 'Em Em Em Em', 'A7 A7 A7 A7', 'A7 A7 A7 A7', 'D7 D7 D7 D7', 'D7 D7 D+ D+',
    'G G G G', 'G G G G', 'E7 E7 E7 E7', 'E7 E7 E7 E7', 'A7 A7 A7 A7', 'A7 A7 A7 A7', 'A7 A7 A7 A7', 'A7 A7 Em Em',
    'Am Am Am Am', 'F#dim F#dim D7 D7', 'G G B7 B7', 'Em Em A#dim A#dim', 'D7 D7 A#dim A#dim', 'D7 D7 D7 D7', 'G G A#dim A#dim', 'D7 D7 D+ D+'];

  // ---------------------------------------------------------------------------------------------------------------
  // The arrangement (made here; nothing in it is from a recording or a later edition): music to sit behind the menus,
  // so little happens in it. The band is the title screen's: a tuba on the first and third beats, a banjo's chords on
  // the second and fourth with the brushes, and above them a clarinet and a muted trumpet. Three choruses and round
  // again, so that the same thing does not come back every minute:
  //   the first    the clarinet has the tune as printed; the trumpet answers where it holds a note
  //   the second   the trumpet has the tune; the clarinet answers above it
  //   the third    the two take the tune phrase about, and end it together, the clarinet a third or a sixth above
  // The round begins with the print's first ending (its bar 32: the pick-up) and has no other seam: the last bar of
  // each chorus is the pick-up of the next.
  // The bass, where the print's left hand has one: the F under "it had to be", B and D sharp under "be blue", A and G
  // under "gave me a thrill", G and D sharp under "I love you still", the B flats under the diminished chords.
  const BASS = [
    'G2 - D3 -', 'G2 - G2 F2', 'E2 - B2 -', 'E2 - G#2 -', 'A2 - E3 -', 'A2 - E2 -', 'A2 - E3 -', 'A2 - C#3 -',
    'D3 - A2 -', 'D3 - B2 D#3', 'E3 - B2 -', 'E2 - B2 -', 'A2 - E3 -', 'A2 - E2 -', 'D3 - A2 -', 'D3 - F#2 -',
    'G2 - D3 -', 'G2 - G2 F2', 'E2 - B2 -', 'E2 - G#2 -', 'A2 - E3 -', 'A2 - E2 -', 'A2 - E3 -', 'A2 - E2 G2',
    'A2 - G2 -', 'F#2 - D3 -', 'G2 - D#3 -', 'E3 - Bb2 -', 'A2 - Bb2 -', 'A2 - D3 -', 'G2 - Bb2 -', 'A2 - D3 -'];
  // the banjo's chords
  const VOICING = { G: [59, 62, 67], E7: [56, 62, 64], A7: [57, 61, 67], D7: [57, 60, 66], B7: [57, 63, 66], Em: [59, 64, 67], Am: [57, 60, 64],
                    'D+': [58, 62, 66], 'F#dim': [57, 60, 63, 66], 'A#dim': [58, 61, 64, 67] };
  // the answers, by bar of the chorus: the trumpet's in the first chorus, the clarinet's in the second
  const TRPT_1 = { 3: 'r/q B4/e D5/e E5/h', 7: 'r/q C#5/e E5/e G5/q E5/q', 11: 'r/q B4/e E5/e G5/q E5/q', 15: 'r/q F#5/e E5/e D5/q C5/q',
                   19: 'r/q E5/e D5/e B4/h', 23: 'r/q G5/e E5/e C#5/q E5/q' };
  const CLAR_2 = { 3: 'r/q G#5/e B5/e D6/q B5/q', 7: 'r/q A5/e G5/e E5/e C#5/e E5/q', 11: 'r/q G5/e E5/e B4/e E5/e G5/q', 15: 'r/q D5/e F#5/e A5/e C6/e A5/q',
                   17: 'r/h D5/e G5/e B5/q', 19: 'r/q B5/e G#5/e E5/e D5/e E5/q', 23: 'r/q E5/e G5/e A5/q G5/q' };
  // the third chorus: who has the notes that begin in each bar (0: the pick-up before it); and the clarinet's line over
  // the trumpet at the end
  const TRADE = { 0: 'clar', 2: 'trpt', 4: 'clar', 5: 'clar', 6: 'clar', 8: 'trpt', 10: 'clar', 12: 'trpt', 13: 'trpt', 14: 'trpt', 16: 'clar', 18: 'trpt',
                  20: 'clar', 21: 'clar', 22: 'clar', 24: 'trpt', 25: 'clar', 26: 'trpt', 27: 'clar', 28: 'trpt', 29: 'trpt', 30: 'trpt' };
  const CLAR_3 = { 28: '-/q D5/q C#5/e B4/e C#5/e D5/e+h', 29: '-/h C#5/e B4/e C#5/e D5/e+h', 30: '-/h D5/e F#5/e D5/e B4/e+h.' };
  // the end of every chorus, where the print's voice rests: whoever has just played the tune out rounds it off with three
  // notes, and the other takes the pick-up
  const TURN = { 31: 'r/h. E5/e C#5/e', 32: 'D5/q' }, TURNS_IT = ['clar', 'trpt', 'trpt'];
  const LEAD = { clar: 1.12, trpt: 0.8 };  // how loud each plays the tune: set so that the three choruses are about as loud as one another
  const CHORUSES = 3, BARS = 32 * CHORUSES, LOOP = BARS * 4 * BEAT;

  let made = null;
  function piece() {
    if (made) return made;
    const band = [], tune = [];
    const note = (i, p, d, m, v, art) => band.push({ t: tsec(p), d: Math.max(0.05, (tsec(p + d) - tsec(p)) * art), m, i, v });
    // a line's notes: the short ones joined, a long one let go a little before its end
    const line = (i, bar, str, v, lead) => { for (const e of parse(str, bar * BAR)) { note(i, e.p, e.d, e.m, v * (e.d >= 12 ? 1 : 0.92), e.d >= 12 ? 0.9 : e.d >= 6 ? 0.92 : 0.97); if (lead) tune.push({ t0: tsec(e.p), t1: tsec(e.p + e.d), m: e.m, i, text: e.text }); } };
    for (let c = 0; c < CHORUSES; c++) for (let k = 1; k <= 32; k++) {
      const bar = (c * 32 + k) % BARS, p = bar * BAR;      // (the round begins at the third chorus's bar 32)
      // the tuba and the banjo; the brushes with the banjo
      const ch = CHORDS[k - 1].split(' '), bs = BASS[k - 1].split(' ');
      bs.forEach((x, j) => { if (x !== '-') note('tuba', p + j * TQ, j === 3 ? 4 : 5, midi(x), j === 3 ? 0.75 : 0.95, 1); });
      for (const j of [1, 3]) {
        VOICING[ch[j]].forEach((m, n) => band.push({ t: tsec(p + j * TQ) + 0.01 * n, d: 0.1, m, i: 'banjo', v: (c === 1 ? 0.7 : 0.8) * (j === 3 ? 0.9 : 1) }));
        band.push({ t: tsec(p + j * TQ), i: 'brush', v: j === 1 ? 1 : 0.8 });
      }
      // the tune: the notes that begin in this bar (in bar 32, the pick-up of the chorus that follows)
      const cc = k === 32 ? (c + 1) % CHORUSES : c, kk = k === 32 ? 0 : k;
      const who = cc === 0 ? 'clar' : cc === 1 ? 'trpt' : TRADE[kk];
      if (who) line(who, bar, CHORUS[k - 1], LEAD[who], true);
      // the answers
      if (c === 0 && TRPT_1[k]) line('trpt', bar, TRPT_1[k], 0.55);
      if (c === 1 && CLAR_2[k]) line('clar', bar, CLAR_2[k], 0.5);
      if (c === 2 && CLAR_3[k]) line('clar', bar, CLAR_3[k], 0.6);
      if (TURN[k]) line(TURNS_IT[c], bar, TURN[k], 0.6);
    }
    band.sort((a, b) => a.t - b.t); tune.sort((a, b) => a.t0 - b.t0);
    made = { band, tracks: null, tune, lead: tune.map((e) => ({ t: e.t0, d: e.t1 - e.t0 })) };
    return made;
  }
  return { level: LEVEL, bar: 4 * BEAT, loop: LOOP, piece };
});
