#!/usr/bin/env python3
"""The languages of the page. Every word it shows stands in plain text files, a folder to a language, apart from the code;
this makes of them what the page loads, and says what each language still wants.

    languages.txt              the languages, one English name to a line (# begins a note)
    lang/<slug>/labels.txt     the words of one language, `name = text` to a line; lang/english/labels.txt is the page's English.
                               The slug is the name in small letters, with a hyphen for whatever is neither letter nor figure:
                               chinese-traditional, portuguese-brazil
    lang/<slug>/about.md ...   its texts for About, News and Help; the English ones are at the top of the repository
    lang/made_from.json        from which English each label and each text was made (`made` and `fill` keep it)

    python3 tools/languages.py build                  make web/lang/ and put the English into web/index.html (every `make` does)
    python3 tools/languages.py status [SLUG ...]      what each language wants
    python3 tools/languages.py status --todo SLUG     only the labels that want work, as a labels.txt to fill in
    python3 tools/languages.py fill SLUG FILE         put a list filled in so into lang/SLUG/labels.txt, each label in its place
    python3 tools/languages.py made SLUG ... | --all  these translations, as they stand, were made from the English as it stands

What the page shows of a language: every label it has, though its English has changed since (a translation is nearly always
still right); in English a label that is missing, or whose words in braces are not those of the English. A text (.md) only
if it was made from the English one as it now is: else the page shows the English one. No fault in a language's files stops
the build; each is told in a line. What is built depends on the files alone, so that a second run changes nothing.

A wording changed by hand is known by not being the one recorded in made_from.json. `made` leaves that so: it records afresh
only what is new or had its English changed. (`made --afresh` records everything as it stands: for translations gone over
once more by whoever made them, whose changes are no edits by hand.)
"""
import contextlib, hashlib, html, json, os, re, signal, sys, unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST, SRC, WEB = os.path.join(ROOT, 'languages.txt'), os.path.join(ROOT, 'lang'), os.path.join(ROOT, 'web')
OUT, MADE = os.path.join(WEB, 'lang'), os.path.join(SRC, 'made_from.json')
TEXTS = ('about.md', 'news.md', 'help.md')
SETTINGS = ('language', 'codes', 'clock', 'decimal')                  # what stands at the head of a labels.txt, before the labels (and see dates_of)
MARK = '// Made by tools/languages.py from languages.txt and lang/: do not edit.\n'
LINE = re.compile(r'^\s*([a-z][a-z0-9_.]*)\s*=\s*(.*?)\s*$')


def say(*what): print('languages:', *what)
said = {}                                                            # what there is to say of a language's files while the page's are made: each thing once, with all the languages of which it is so
def tell(slug, what): said.setdefault(what, []).append(slug)
def path_of(slug, name): return os.path.join(SRC, slug, name)
def held(text): return set(re.findall(r'\{(\w+)\}', text))          # its words in braces
def mark_of(text): return hashlib.sha256(text.encode()).hexdigest()[:8]
def text_mark(text): return mark_of(' '.join(text.split()))           # (of a .md: lines broken elsewhere are not another text)


def some(names, most=12):
    names = list(names)
    return ', '.join(names[:most]) + (' and %d more' % (len(names) - most) if len(names) > most else '')


def read(path):
    """The text of a file, or None if it is not there (whatever an editor may have left in it: a mark at its beginning, the
    line ends of Windows, a letter in some other encoding)."""
    try:
        with open(path, encoding='utf-8-sig', errors='replace') as f: return f.read()
    except OSError: return None


def put(path, text):
    """Write a file, unless it is so already."""
    try:
        with open(path, 'rb') as f:
            if f.read() == text.encode(): return
    except OSError: pass
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f: f.write(text.encode())


def slug_of(name):
    plain = unicodedata.normalize('NFKD', name).encode('ascii', 'ignore').decode()
    return re.sub(r'[^a-z0-9]+', '-', plain.lower()).strip('-')


def languages():
    """The slugs and names of languages.txt, in its order. English is always one of them: the page falls back to it."""
    out = {}
    for line in (read(LIST) or '').split('\n'):
        name = line.split('#')[0].strip()
        if name and slug_of(name): out.setdefault(slug_of(name), name)
        elif name: say('languages.txt: "%s" has no name in English letters, left out' % name)
    out.setdefault('english', 'English')
    return out


class Labels:
    """One labels.txt: its settings, its labels, and the lines that are neither."""
    def __init__(self, text):
        self.lines, self.settings, self.labels, self.bad, self.twice = text.split('\n'), {}, {}, [], []
        for i, line in enumerate(self.lines, 1):
            if not line.strip() or line.lstrip().startswith('#'): continue
            m = LINE.match(line)
            if not m or '\ufffd' in line: self.bad.append((i, line.strip())); continue
            to = self.labels if '.' in m[1] else self.settings
            if m[1] in to: self.twice.append(m[1])
            if m[2]: to[m[1]] = m[2]


def labels_of(slug):
    text = read(path_of(slug, 'labels.txt'))
    return None if text is None else Labels(text)


def sorted_out(own, en):
    """The labels of a language that can be shown; and the names of those missing, of those with other words in braces, of those the English has not."""
    wrong = [k for k in en.labels if k in own.labels and held(own.labels[k]) != held(en.labels[k])]
    return ({k: own.labels[k] for k in en.labels if k in own.labels and k not in wrong},
            [k for k in en.labels if k not in own.labels], wrong, [k for k in own.labels if k not in en.labels])


# ---- from which English each was made ----

def made_from(strict=False):
    text = read(MADE)
    if text is None or not text.strip(): return {}
    try: return {slug: {k: (en, own) for k, (en, own) in rec.items()} for slug, rec in json.loads(text).items()}
    except (ValueError, AttributeError, TypeError) as e:
        if strict: sys.exit('lang/made_from.json cannot be read (%s): mend it first' % e)
        say('lang/made_from.json cannot be read (%s): the page shows the English texts until it is mended' % e)
        return {}


@contextlib.contextmanager
def records():
    """made_from.json read, changed and written again, by one at a time: several may be at work, each on a language."""
    os.makedirs(SRC, exist_ok=True)
    with open(MADE, 'a+', encoding='utf-8') as f:
        try: import fcntl; fcntl.flock(f, fcntl.LOCK_EX)
        except ImportError: pass
        rec = made_from(strict=True)
        yield rec
        block = lambda r: ',\n'.join('  %s: %s' % (json.dumps(k), json.dumps(r[k])) for k in sorted(r))      # (a line to each, so that two people's changes can be merged)
        f.seek(0); f.truncate()
        f.write('{\n' + ',\n'.join(' %s: {\n%s\n }' % (json.dumps(s), block(rec[s])) for s in sorted(rec) if rec[s]) + '\n}\n')


def state(rec, english, own, mark=mark_of):
    """How a translation stands to its English: missing, new (not recorded), stale (the English has changed since) or made; and if it was changed by hand since."""
    if own is None: return 'missing', False
    if rec is None: return 'new', False
    return 'made' if rec[0] == mark(english) else 'stale', rec[1] != mark(own)


# ---- what the page loads ----

def hard(text):
    """The railroad's name is broken only after its "&", and one last word after it goes with "Milwaukee"."""
    return re.sub(r'Chicago North Shore & Milwaukee( (?=\S+$))?', lambda m: 'Chicago\u00a0North\u00a0Shore\u00a0& Milwaukee' + ('\u00a0' if m[1] else ''), text)


def js(value): return json.dumps(value, ensure_ascii=False).replace('\u2028', '\\u2028').replace('\u2029', '\\u2029')


def words_js(settings, labels, texts=()):
    """One language as the page has it: its clock, its decimal mark, its own dates if it brings them, which texts it has, its words."""
    head = {'clock': int(settings['clock']), 'decimal': settings['decimal'], **settings['dates'], 'texts': list(texts)}
    return '{\n' + ''.join(' %s: %s,\n' % (js(k), js(v)) for k, v in head.items()) + ' "words": {\n' + ',\n'.join('  %s: %s' % (js(k), js(hard(v))) for k, v in labels.items()) + '\n }\n}'


def dates_of(slug, settings):
    """A language whose dates not every browser can write (Chrome has no Icelandic) may bring its own at the head of its
    labels.txt: `months = ` and their 12 names, `weekdays = ` and their 7 from Sunday on, `date = {weekday}, {day}. {month} {year}`."""
    months, days, date = settings.get('months', '').split(), settings.get('weekdays', '').split(), settings.get('date', '')
    if not (months or days or date): return {}
    if len(months) == 12 and len(days) == 7 and held(date) == {'weekday', 'day', 'month', 'year'}: return {'months': months, 'weekdays': days, 'date': date}
    tell(slug, 'its own dates want 12 months, 7 weekdays and a date with {weekday}, {day}, {month} and {year}: not used')
    return {}


def head_of(slug, own):
    """The settings at the head of a language's labels.txt, each mended if it is not what it should be."""
    s = {'language': own.settings.get('language', ''), 'codes': own.settings.get('codes', '').replace(',', ' ').split()}
    if not s['language']: tell(slug, 'no `language = ` at the head of its labels.txt: listed by its English name')
    if not s['codes']: tell(slug, 'no `codes = ` at the head of its labels.txt: only chosen in Settings, never found by itself')
    for k, good, other in (('clock', lambda v: v in ('12', '24'), '24'), ('decimal', lambda v: len(v) == 1 and not v.isalnum(), '.')):
        s[k] = own.settings.get(k, '')
        if not good(s[k]): tell(slug, '`%s = %s` at the head of its labels.txt: taken as %s' % (k, s[k], other)); s[k] = other
    s['dates'] = dates_of(slug, own.settings)
    return s


TAG = re.compile(r'<([a-zA-Z][\w-]*)((?:[^>"]|"[^"]*")*)>')


def closing(page, name, at):
    """Where the element whose tag ends at `at` is closed: where its closing tag begins, and ends."""
    depth = 1
    for m in re.compile(r'<(/?)%s\b(?:[^>"]|"[^"]*")*>' % name).finditer(page, at):
        depth += -1 if m[1] else 1
        if not depth: return m.start(), m.end()
    raise ValueError('web/index.html: <%s> is not closed' % name)


def english_into(page, words):
    """The English words put where index.html has their labels: data-t="label" on the element whose text it is (and nothing
    but its text, except that an element marked data-p="name" stands for {name} in it), data-t-label and data-t-title for its
    aria-label and title. The page, and the labels that could not be put."""
    plain, quoted = lambda s: html.escape(hard(s), quote=False).replace('\u00a0', '&nbsp;'), lambda s: html.escape(s, quote=False).replace('"', '&quot;')
    out, at, amiss = [], 0, []
    while True:
        m = TAG.search(page, at)
        if not m: return ''.join(out) + page[at:], amiss
        tag = m[0]
        for mark, attr in (('data-t-label', 'aria-label'), ('data-t-title', 'title')):
            k = re.search(r'\s%s="([^"]*)"' % mark, tag)
            if not k: continue
            if k[1] not in words: amiss.append(k[1]); continue
            now = ' %s="%s"' % (attr, quoted(words[k[1]])); tag, n = re.subn(r'\s%s="[^"]*"' % attr, lambda _: now, tag)
            if not n: tag = tag.replace(k[0], k[0] + now)
        out.append(page[at:m.start()] + tag); at = m.end()
        k = re.search(r'\sdata-t="([^"]*)"', tag)
        if not k: continue
        end = closing(page, m[1], at)[0]; inside = rest = page[at:end]; parts = {}
        for p in TAG.finditer(inside):
            who = re.search(r'\sdata-p="([^"]*)"', p[0])
            if who: parts[who[1]] = inside[p.start():closing(inside, p[1], p.end())[1]]; rest = rest.replace(parts[who[1]], '')
        if k[1] not in words or TAG.search(rest) or held(words[k[1]]) != set(parts): amiss.append(k[1]); continue
        out += [parts[s] if i % 2 else plain(s) for i, s in enumerate(re.split(r'\{(\w+)\}', words[k[1]]))]; at = end


def build():
    en, names, rec = labels_of('english'), languages(), made_from()
    if en is None or not en.labels: say('lang/english/labels.txt is not there or has no label: nothing is made'); return
    files, listed, waiting, answers = {}, [], [], {}
    for slug, name in names.items():
        own = labels_of(slug)
        if own is None: waiting.append(slug); continue
        s, texts = head_of(slug, own), []
        for i, line in own.bad: tell(slug, 'line %d is not `name = text`, skipped: %s' % (i, line[:60]))
        if slug != 'english':
            good, missing, wrong, unknown = sorted_out(own, en)
            for what, which in (('labels missing, in English for now', missing), ('labels whose words in braces are not those of the English, in English for now', wrong), ('labels the English has not', unknown)):
                if which: tell(slug, '%s (%d): %s' % (what, len(which), some(which)))
            for t in TEXTS:
                english, text = read(os.path.join(ROOT, t)), read(path_of(slug, t))
                if english is None or text is None: continue
                how = state(rec.get(slug, {}).get(t), english, text, text_mark)[0]
                if how == 'made': texts.append(t); files[slug + '/' + t] = text
                else: tell(slug, 'the page shows the English %s: the translated one %s' % (t, 'was made from an older text' if how == 'stale' else 'is not recorded yet (`made`)'))
            files[slug + '.js'] = MARK + 'window.ElWords = ' + words_js(s, good, texts) + ';\n'
        for c in s['codes']:
            if answers.setdefault(c.lower(), slug) != slug: tell(slug, 'a browser that asks for %s gets %s, which stands before it in the list' % (c, answers[c.lower()]))
        listed.append({'slug': slug, 'name': s['language'] or name, 'codes': s['codes'], 'hash': mark_of(files[slug + '.js']) if slug != 'english' else ''})
        if slug == 'english': english_words = words_js(s, en.labels)
    for slug in waiting: tell(slug, 'no labels.txt yet, left out of the page\'s list')
    for what, slugs in said.items(): say('%s: %s' % ('every one' if len(slugs) == len(listed) - 1 > 1 else ', '.join(slugs), what))
    files['languages.js'] = MARK + 'window.ElLanguages = {\n list: [\n' + ',\n'.join('  ' + js(x) for x in listed) + '\n ],\n english: ' + english_words + '\n};\n'
    for name, text in files.items(): put(os.path.join(OUT, *name.split('/')), text)
    # what an earlier run made and this one did not: a language taken off the list, a text that is no longer the English one's
    for d, _, there in os.walk(OUT, topdown=False):
        for f in there:
            p = os.path.join(d, f)
            if os.path.relpath(p, OUT).replace(os.sep, '/') not in files and (f in TEXTS or (f.endswith('.js') and (read(p) or '').startswith(MARK))): os.remove(p)
        if d != OUT and not os.listdir(d): os.rmdir(d)
    # the page itself: its English, and the two scripts asked for by what is in them, so that no browser goes on with an old one
    p = os.path.join(WEB, 'index.html'); page, amiss = english_into(read(p), en.labels)
    if amiss: say('web/index.html keeps the words it has where a label is not in lang/english/labels.txt, or stands on an element with more in it than the words: ' + ', '.join(sorted(set(amiss))))
    for script, text in (('lang/languages', files['languages.js']), ('words', read(os.path.join(WEB, 'words.js')) or '')):
        page = re.sub(r'(<script src="%s\.js)(?:\?v=\w*)?"' % script, lambda m: '%s?v=%s"' % (m[1], mark_of(text)), page)
    # and its own pictures likewise: a browser keeps one for hours (0.3.39 came up with the new title laid over the picture of the old one)
    def picture(m):
        f = os.path.join(WEB, m[1])
        if not os.path.exists(f): return m[0]
        with open(f, 'rb') as h: return 'url(%s?v=%s)' % (m[1], hashlib.sha256(h.read()).hexdigest()[:8])
    page = re.sub(r'url\(([\w./-]+\.(?:svg|png|jpg|webp))(?:\?v=\w*)?\)', picture, page)
    put(p, page)
    say('%d on the page: %s' % (len(listed), ', '.join(x['slug'] for x in listed)))


# ---- what is still to be done ----

def standing(slug, en, rec):
    """What a language wants: a line for each kind of thing; the labels that want work; and those changed by hand whose English is as it was."""
    own, rec = labels_of(slug), rec.get(slug, {})
    if own is None: own = Labels('')
    good, missing, wrong, unknown = sorted_out(own, en); how = {k: state(rec.get(k), en.labels[k], own.labels[k]) for k in good}
    stale, new = ([k for k in good if how[k][0] == s] for s in ('stale', 'new'))
    out = ['%s (%d): %s' % (what, len(which), some(which)) for what, which in (
        ('settings missing at the head of its labels.txt', [k for k in SETTINGS if k not in own.settings]), ('labels missing', missing),
        ('labels whose English has changed since', [k + (' (changed by hand)' if how[k][1] else '') for k in stale]),
        ('labels whose words in braces are not those of the English', wrong), ('labels the English has not', unknown), ('labels that stand twice (the last counts)', own.twice),
        ('lines that are not `name = text`', ['line %d' % i for i, _ in own.bad]), ('labels not recorded yet (`made %s`)' % slug, new)) if which]
    for t in TEXTS:
        english, text = read(os.path.join(ROOT, t)), read(path_of(slug, t))
        if english is None: continue
        s, by_hand = state(rec.get(t), english, text, text_mark)
        if s != 'made': out.append(t + {'missing': ' missing', 'new': ' not recorded yet (`made %s`)' % slug, 'stale': ' made from an older English text, not shown'}[s] + (' (and changed by hand)' if by_hand else ''))
    return out, [k for k in en.labels if k in missing + stale + wrong], [k for k in good if how[k] == ('made', True)]


def status(slugs):
    en, rec, names = labels_of('english'), made_from(), languages()
    if en is None: sys.exit('there is no lang/english/labels.txt')
    # (the labels the page asks for: those that stand in quotes in its files. A name such as help.md is a file's)
    page = ''.join(read(os.path.join(WEB, f)) or '' for f in ('index.html', 'electroliner.js', 'words.js')); groups = {k.split('.')[0] for k in en.labels}
    asked = {k for k in re.findall(r'''["']([a-z]+\.[a-z0-9_]+)["']''', page) if k.split('.')[0] in groups and not re.search(r'\.(md|json|js|txt|png|svg)$', k)}
    print('English: %d labels, %d words' % (len(en.labels), sum(len(v.split()) for v in en.labels.values())))
    for what, which in (('the page asks for and does not find', sorted(asked - set(en.labels))), ('the page does not ask for', [k for k in en.labels if k not in asked]), ('that stand twice (the last counts)', en.twice)):
        if which: print('  labels %s (%d): %s' % (what, len(which), some(which, 40)))
    want, looked = 0, [s for s in names if s != 'english' and (not slugs or s in slugs)]
    for slug in looked:
        if read(path_of(slug, 'labels.txt')) is None: print('%s: no lang/%s/labels.txt yet' % (names[slug], slug)); want += 1; continue
        out, _, hand = standing(slug, en, rec); want += bool(out)
        print('%s: %s' % (names[slug], 'wants something' if out else 'done') + (' (changed by hand since they were made, and to be left so: %s)' % some(hand) if hand else ''))
        for line in out: print('  ' + line)
    for slug in slugs:
        if slug not in names: print('%s is not in languages.txt' % slug)
    print('%d of %d languages want something' % (want, len(looked)))


def between(en):
    """For each name in the English labels.txt, in its order, the lines that stand over it, from the name before it on: blank ones, headings, notes."""
    out, over = {}, []
    for line in en.lines:
        m = None if line.lstrip().startswith('#') else LINE.match(line)
        if m: out.setdefault(m[1], over); over = []
        else: over = over + [line]
    return out


def todo(slug):
    """The labels of a language that want work, under the headings and notes that go for them, as a labels.txt to fill in."""
    en, rec, own = labels_of('english'), made_from(), labels_of(slug) or Labels('')
    out, want, _ = standing(slug, en, rec); want = set(want) | {k for k in SETTINGS if k not in own.settings}
    print('# %s: fill in what stands after each " = ", then `python3 tools/languages.py fill %s THIS_FILE`' % (slug, slug))
    for line in out:
        if '.md ' in line: print('# also: ' + line)
    now, said = [None, None, None], [None, None, None]                 # the heading, the smaller heading and the note that go for a label, and those printed last
    for k, over in between(en).items():
        for line in over:
            if line.startswith('# ==='): now = [line, None, None]
            elif line.startswith('# ---'): now = [now[0], line, None]
        notes = [line for line in over if line.startswith('#') and not re.match(r'# (===|---)', line)]
        if notes: now[2] = '\n'.join(notes[-1:] if k == SETTINGS[0] else notes)      # (over the first stand the notes for the whole file too)
        if k not in want: continue
        for i in range(3):
            if now[i] and (now[i] != said[i] or now[:i] != said[:i]): print('\n' + now[i])
        said = list(now); have, english = own.labels.get(k), en.labels.get(k, en.settings.get(k, '')); how, by_hand = state(rec.get(slug, {}).get(k), english, have)
        print('# English: ' + english + (' (changed since this was translated%s)' % (', and this was changed by hand' if by_hand else '') if how == 'stale' else ''))
        print('%s = %s' % (k, have or ''))


# ---- what has been done ----

def fill(slug, path):
    """A list filled in put into the language's labels.txt, and recorded: a label that is there has its line changed, a new one
    is put after the one it follows in the English file, with the notes that stand over it there. The rest is not touched."""
    en, own, text = labels_of('english'), labels_of(slug) or Labels(''), read(path)
    if text is None: sys.exit('there is no ' + path)
    new, lines, over, done = Labels(text), own.lines if own.lines != [''] else [], between(en), []; names, given = list(over), {**new.settings, **new.labels}
    place = lambda k: next((i for i, line in enumerate(lines) if not line.lstrip().startswith('#') and (LINE.match(line) or ('', ''))[1] == k), None)
    for i, line in new.bad: print('line %d is not `name = text`, skipped: %s' % (i, line[:60]))
    for k in given:
        if k not in over: print('%s: the English has no such label, skipped' % k)
        elif k in en.labels and held(given[k]) != held(en.labels[k]): print('%s: its words in braces are not those of the English, skipped: %s' % (k, given[k]))
        else: done.append(k)
    for i, k in enumerate(names):
        if k not in done: continue
        at = place(k)
        if at is not None: lines[at] = '%s = %s' % (k, given[k]); continue
        at, notes = next((j + 1 for j in map(place, reversed(names[:i])) if j is not None), 0), over[k]
        if notes and lines[at:at + len(notes)] == notes: at, notes = at + len(notes), []      # (they stand there already, over the label that came next until now)
        lines[at:at] = notes + ['%s = %s' % (k, given[k])]
    if not done: print('nothing to put in'); return
    with records() as rec:
        put(path_of(slug, 'labels.txt'), '\n'.join(lines).rstrip('\n') + '\n')
        for k in done:
            if k in en.labels: rec.setdefault(slug, {})[k] = (mark_of(en.labels[k]), mark_of(given[k]))
    print('%s: %d put in and recorded' % (slug, len(done)))


def made(slugs, afresh):
    en = labels_of('english')
    with records() as all_of_them:
        for slug in slugs:
            own = labels_of(slug)
            if own is None: print('%s: no labels.txt yet' % slug); continue
            good, missing, wrong, _ = sorted_out(own, en); old, now, hand = all_of_them.get(slug, {}), {}, []
            for k, english, text, mark in [(k, en.labels[k], good[k], mark_of) for k in good] + [(t, read(os.path.join(ROOT, t)), read(path_of(slug, t)), text_mark) for t in TEXTS]:
                if english is None or text is None: continue
                if state(old.get(k), english, text, mark) == ('made', True) and not afresh: now[k] = old[k]; hand.append(k)
                else: now[k] = (mark(english), mark(text))
            all_of_them[slug] = now
            print('%s: %d labels and %d texts recorded' % (slug, len(good), sum(t in now for t in TEXTS)) + (', %d still to be done' % len(missing + wrong) if missing or wrong else '')
                  + ('; %d of them known as changed by hand since they were made: %s' % (len(hand), some(hand)) if hand else ''))


def main(args):
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, 'reconfigure'): stream.reconfigure(encoding='utf-8', errors='replace')
    if hasattr(signal, 'SIGPIPE'): signal.signal(signal.SIGPIPE, signal.SIG_DFL)      # (so that `... | head` ends without a complaint)
    what, flags, rest = args[0] if args else '', {a for a in args[1:] if a.startswith('--')}, [a for a in args[1:] if not a.startswith('--')]
    def known(slugs):
        names = languages()
        for s in slugs:
            if s not in names or s == 'english': sys.exit('%s: not one of the languages to translate into (languages.txt)' % s)
        return slugs
    if what == 'build' and not flags and not rest: build()
    elif what == 'status' and not flags: status(rest)
    elif what == 'status' and flags == {'--todo'} and len(rest) == 1: todo(*known(rest))
    elif what == 'fill' and not flags and len(rest) == 2: known(rest[:1]); fill(*rest)
    elif what == 'made' and flags <= {'--all', '--afresh'} and bool(rest) != ('--all' in flags): made(known(rest) or [s for s in languages() if s != 'english' and labels_of(s)], '--afresh' in flags)
    else: sys.exit(__doc__[__doc__.index('    python3 tools'):__doc__.index('What the page shows')].rstrip())


if __name__ == '__main__': main(sys.argv[1:])
