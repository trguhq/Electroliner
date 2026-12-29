// The page's words in the reader's language. The words stand in plain text files, a folder to a language (lang/ at the top of
// the repository); tools/languages.py makes of them lang/languages.js, the list of languages with the English, and a script
// for each other language. This runs in the head of the page, before anything of it is drawn: it finds the language and has
// its script loaded while the page is still being read. The page's own scripts ask for every word by its label: Words.T('title.start').
'use strict';
window.Words = (() => {
  const { list, english } = window.ElLanguages || { list: [], english: { clock: 12, decimal: '.', texts: [], words: {} } };
  const page = document.documentElement, ENGLISH = { slug: 'english', codes: ['en'] };

  // Which language: the one chosen in Settings (kept in the browser as `el-lang`), else the first of those the browser asks for that
  // there is: its whole code, then its shorter forms (fr-CA, fr; zh-Hant-HK, zh-Hant, zh); else English.
  const find = (slug) => list.find((x) => x.slug === slug);
  const kept = () => { try { return localStorage.getItem('el-lang') || ''; } catch (e) { return ''; } };
  const answer = (code) => {
    for (let c = String(code).toLowerCase(); c; c = c.slice(0, Math.max(0, c.lastIndexOf('-')))) { const x = list.find((l) => l.codes.some((k) => k.toLowerCase() === c)); if (x) return x; }
    return null;
  };
  const wanted = () => find(kept()) || (navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language]).map(answer).find(Boolean) || ENGLISH;
  const lang = wanted();
  let own = english;                                    // the words in use: the English, until those of another language are there
  const show = () => page.classList.remove('unworded');
  if (lang.slug !== 'english') {
    page.classList.add('unworded'); setTimeout(show, 1000);      // (the page is not seen in English first: index.html hides it until its words are in, and never longer than a second)
    document.write('<script src="lang/' + lang.slug + '.js?v=' + lang.hash + '"><\/script>');
  }

  // A label's text, each word in braces filled in from `values`; in English if the language has not the label. It is cut at its braces once.
  const cut = new Map();
  const parts = (key) => { let p = cut.get(key); if (!p) { const t = own.words[key] || english.words[key] || key; cut.set(key, p = t.split(/\{(\w+)\}/)); } return p; };
  const T = (key, values) => { const p = parts(key); let s = p[0]; for (let i = 1; i < p.length; i += 2) s += (values && values[p[i]] != null ? values[p[i]] : '{' + p[i] + '}') + p[i + 1]; return s; };
  // The same for what is put together as HTML: the files are edited by hand, and a < or & in one is to do no harm.
  const safe = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  const TH = (key, values) => safe(T(key, values));

  // Figures with the language's decimal mark; the time of day by its clock, from the seconds since midnight: 9:05 a.m. or 09:05
  // (`form` 1: as short as it can be, for the timetable card; `hour`: the hour alone, for a list of hours; `timeParts`: the figures, and what stands beside them).
  const num = (x, digits) => x.toFixed(digits).replace('.', own.decimal), two = (n) => String(n).padStart(2, '0');
  const AM = ['time.am', 'time.am_card', 'time.am_alone'], PM = ['time.pm', 'time.pm_card', 'time.pm_alone'];
  const figures = (h, m) => (own.clock === 24 ? two(h) : (h + 11) % 12 + 1) + m;
  const withHalf = (h, time, form) => (own.clock === 24 ? time : T((h < 12 ? AM : PM)[form || 0], { time }));
  const at = (sec) => { const t = Math.floor(sec / 60) % 1440; return [Math.floor(t / 60), ':' + two(t % 60)]; };
  const time = (sec, form) => { const [h, m] = at(sec); return withHalf(h, figures(h, m), form); };
  const timeParts = (sec) => { const [h, m] = at(sec); return [figures(h, m), own.clock === 24 ? '' : T((h < 12 ? AM : PM)[2])]; };
  const hour = (h) => withHalf(h, figures(h, ''), 0);

  // Dates in words, by the browser's own knowledge of the language; by the language's own names of months and days where its file
  // brings them (Chrome has no Icelandic); by figures where there is neither. In English as they have always been here.
  const local = (d, what) => {      // what: 'day' (Tuesday, June 6, 1950), 'date' (June 6, 1950), 'month' (June); d: a date in UTC
    if (own.months) {
      const v = { weekday: own.weekdays[d.getUTCDay()], day: d.getUTCDate(), month: own.months[d.getUTCMonth()], year: d.getUTCFullYear() };
      return what === 'month' ? v.month : (what === 'date' ? own.date.replace(/\{weekday\}\W*(?=\{)/, '') : own.date).replace(/\{(\w+)\}/g, (all, k) => v[k]);
    }
    const o = { timeZone: 'UTC', month: 'long' }; if (what !== 'month') { o.day = o.year = 'numeric'; if (what === 'day') o.weekday = 'long'; }
    const code = own === english ? 'en-US' : lang.codes[0];
    try { if (Intl.DateTimeFormat.supportedLocalesOf(code).length) return d.toLocaleDateString(code, o); } catch (e) { /* no such code */ }
    return what === 'month' ? String(d.getUTCMonth() + 1) : d.toISOString().slice(0, 10);
  };
  const day = (() => { let last = NaN, text = ''; return (d) => { if (+d !== last) { last = +d; text = local(d, 'day'); } return text; }; })();      // (the last one kept: every frame asks for the run's, and putting a date into words takes a third of a millisecond)
  const month = (n) => local(new Date(Date.UTC(1950, n - 1, 1)), 'month');
  const dateOrder = () => {      // which comes first in a date: month, day, year in English
    const code = own === english ? 'en-US' : lang.codes[0], known = /^(day|month|year)$/;
    try { if (Intl.DateTimeFormat.supportedLocalesOf(code).length) return new Intl.DateTimeFormat(code).formatToParts(new Date()).map((x) => x.type).filter((x) => known.test(x)); } catch (e) { /* no such code */ }
    return ['day', 'month', 'year'];
  };
  const date = (d) => {      // the day of a moment by the reader's own clock; in English as the reader's own English has it
    if (own === english && /^en\b/i.test(navigator.language || '')) return d.toLocaleDateString(undefined, { day: 'numeric', month: 'long', year: 'numeric' });
    return local(new Date(Date.UTC(d.getFullYear(), d.getMonth(), d.getDate())), 'date');
  };

  // The words put into the page, once its markup is there (index.html calls this right after it). The English stands in it already
  // (tools/languages.py): data-t on an element whose text is a label's, with data-p on one in it that stands for a word in braces; data-t-label and data-t-title for its aria-label and title.
  const fill = () => {
    if (window.ElWords) {
      own = window.ElWords; cut.clear(); page.lang = lang.codes[0] || '';
      for (const e of document.querySelectorAll('[data-t]')) { const inside = {}; for (const x of e.querySelectorAll('[data-p]')) inside[x.dataset.p] = x; e.replaceChildren(...parts(e.dataset.t).map((s, i) => (i % 2 ? inside[s] || '{' + s + '}' : s))); }
      for (const e of document.querySelectorAll('[data-t-label]')) e.setAttribute('aria-label', T(e.dataset.tLabel));
      for (const e of document.querySelectorAll('[data-t-title]')) e.title = T(e.dataset.tTitle);
    }
    show();
  };

  // One of the page's texts (about.md, news.md, help.md): the language's own if it has one made from the English as it now is, else
  // the English one. `query` and `how` as for the page's other files; it comes as its words and the code of the language they are in.
  const text = async (file, query, how) => {
    const ask = async (at) => { const r = await fetch(at + query, how); if (!r.ok) throw new Error(r.status); return r.text(); };
    if (own.texts.includes(file)) { try { return { text: await ask('lang/' + lang.slug + '/' + file), lang: page.lang }; } catch (e) { /* taken away since: the English one */ } }
    return { text: await ask(file), lang: 'en' };
  };

  return { T, TH, safe, num, time, timeParts, hour, day, month, date, dateOrder, fill, text,
    // for Settings: the languages by their own names, the one chosen there ('' for the browser's), and the choice of another: true if the page is to be loaded again for it
    list: list.map(({ slug, name }) => ({ slug, name })), chosen: () => (find(kept()) || { slug: '' }).slug,
    choose: (slug) => { try { if (slug) localStorage.setItem('el-lang', slug); else localStorage.removeItem('el-lang'); } catch (e) {} return wanted().slug !== lang.slug; } };
})();
