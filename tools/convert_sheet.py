#!/usr/bin/env python3
"""Converts ph3 shot and item sheets (#UserShotData, #UserItemData: .txt) to the TOML sheets the engine reads.

    convert_sheet.py [--force] <file or folder>...

Writes <name>.toml beside each sheet; the old file stays. A folder is searched with its subfolders, and files in it that are no
sheets are left alone. --force overwrites a .toml that is there already. Scripts then have to load the new name.

The new sheet does what the old one did. What the old engine skipped without a word (unknown keys, blocks without an id, the
first of two blocks with the same id) is left out, with a warning that names the line.
"""
import os
import re
import sys
import tomllib

BLENDS = {'ALPHA', 'ADD', 'ADD_RGB', 'ADD_ARGB', 'MULTIPLY', 'SUBTRACT', 'SHADOW', 'ALPHA_INV'}
MOVES = {'NONE', 'TO_POSITION', 'DOWN', 'TO_PLAYER'}
BUILT_IN_ITEMS = set(range(-65536, -65526)) - {-65528}

TOKEN = re.compile(r'''
    (?P<newline>\n)
  | (?P<space>[^\S\n]+|\ufeff)
  | (?P<comment>//[^\n]*|/\*.*?(?:\*/|\Z))
  | (?P<text>"(?:\\.|[^"\\])*")
  | (?P<number>[+-]?(?:\d+\.?\d*|\.\d+))
  | (?P<word>[^\W\d]\w*)
  | (?P<symbol>.)
''', re.X | re.S)


class SheetError(Exception):
    pass


class Token:
    def __init__(self, kind, text, line):
        self.kind, self.text, self.line = kind, text, line


def decode(data):
    if data.startswith((b'\xff\xfe', b'\xfe\xff')):
        return data.decode('utf-16')
    try:
        return data.decode('utf-8-sig')
    except UnicodeDecodeError:
        return data.decode('cp932', errors='replace')


def tokenize(text):
    """The tokens, and the comments as (line, text, has the line to itself)."""
    text = text.replace('\r\n', '\n').replace('\r', '\n')
    tokens, comments, line, alone = [], [], 1, True
    for m in TOKEN.finditer(text):
        kind, part = m.lastgroup, m.group()
        if kind == 'comment':
            body = part[2:] if part.startswith('//') else part[2:].removesuffix('*/')
            for i, row in enumerate(body.split('\n')):
                comments.append((line + i, row.strip(' \t'), alone))
        elif kind == 'newline':
            alone = True
        elif kind != 'space':
            tokens.append(Token(kind, part, line))
            alone = False
        line += part.count('\n')
    return tokens, comments


def whole(text):
    """A whole number as the old engine's atoi reads it: what follows the digits is cut off, and no number is 0."""
    m = re.match(r'\s*[+-]?\d+', text)
    return int(m.group()) if m else 0


def number(text):
    """A number as TOML writes it, with the same digits where TOML allows them."""
    m = re.match(r'\s*([+-]?)(\d*)(?:\.(\d*))?', text)
    sign, integer, fraction = m.groups()
    integer = integer.lstrip('0') or '0'
    return ('-' if sign == '-' else '') + integer + ('.' + fraction if fraction else '')


def quoted(text):
    out = ''
    for c in text:
        if c in '"\\':
            out += '\\' + c
        elif ord(c) < 32 or ord(c) == 127:
            out += '\\u%04x' % ord(c)
        else:
            out += c
    return '"' + out + '"'


def numbers(values):
    return '[' + ', '.join(str(v) for v in values) + ']'


class Converter:
    def __init__(self, text):
        self.tokens, self.comments = tokenize(text)
        self.at = 0
        self.warnings = []

    def warn(self, line, message):
        self.warnings.append((line, message))

    # ---- Reading, as the old engine's Scanner did

    def peek(self, offset=0):
        i = self.at + offset
        return self.tokens[i] if i < len(self.tokens) else Token('end', '', self.tokens[-1].line if self.tokens else 1)

    def value(self, key):
        """What follows `key =`: one token, or the parts of a list in parentheses."""
        if self.peek().text != '=':
            raise SheetError('line %d: %s has no =' % (key.line, key.text))
        self.at += 1
        self.random = self.peek().text == 'rand' and self.peek(1).text == '('
        if self.random:
            self.at += 1
        if self.peek().text != '(':
            token = self.peek()
            if token.kind == 'end' or token.text in '{}':
                raise SheetError('line %d: %s has no value' % (key.line, key.text))
            self.at += 1
            return [token.text]
        self.at += 1
        parts, part = [], ''
        while True:
            token = self.peek()
            if token.kind == 'end' or token.text in ('{', '}'):
                raise SheetError('line %d: the list of %s is not closed' % (key.line, key.text))
            self.at += 1
            if token.text in (',', ')'):
                if part:
                    parts.append(part)
                part = ''
                if token.text == ')':
                    return parts
            else:
                part += token.text

    def list(self, key, least):
        values = self.value(key)
        if len(values) < least:
            raise SheetError('line %d: %s needs %d numbers' % (key.line, key.text, least))
        return values

    def color(self, key):
        return [min(255, max(0, whole(v))) for v in self.list(key, 3)[:3]]

    def blend(self, key):
        word = self.value(key)[0]
        if word in BLENDS:
            return word
        self.warn(key.line, '%s = %s is no blend: the old engine drew it as ALPHA' % (key.text, word))
        return 'ALPHA'

    def boolean(self, key):
        word = self.value(key)[0]
        if word not in ('true', 'false'):
            raise SheetError('line %d: %s is true or false, not %s' % (key.line, key.text, word))
        return word

    def alpha(self, key):
        value = whole(self.value(key)[0])
        if not 0 <= value <= 255:
            self.warn(key.line, 'alpha = %d is outside 0 to 255: cut to that' % value)
        return min(255, max(0, value))

    def skip(self, key, where):
        self.warn(key.line, '%s is not a key of %s: left out' % (key.text, where))
        if self.peek().text == '=':
            self.value(key)
        elif self.peek().text == '{':
            depth = 0
            while self.peek().kind != 'end':
                depth += {'{': 1, '}': -1}.get(self.peek().text, 0)
                self.at += 1
                if depth == 0:
                    return

    def animation(self):
        frames = []
        self.at += 1  # the {
        while self.peek().text != '}':
            key = self.peek()
            if key.kind == 'end':
                raise SheetError('line %d: AnimationData is not closed' % key.line)
            self.at += 1
            if key.kind != 'word':
                continue
            if key.text != 'animation_data':
                self.skip(key, 'AnimationData')
                continue
            values = [whole(v) for v in self.list(key, 5)[:5]]
            if values[0] < 1:
                self.warn(key.line, 'a frame shown for %d frames is never seen: left out' % values[0])
            else:
                frames.append('{ time = %d, rect = %s }' % (values[0], numbers(values[1:])))
        self.at += 1
        return frames

    def block(self, opening, delay):
        """One ShotData or ItemData block: (id, name, keys), or None if the old engine skipped it."""
        shot = opening.text == 'ShotData'
        block = {'line': opening.line, 'id': None, 'name': None, 'pictures': None}
        keys, hits, own = {}, [], dict(delay) if shot else {}
        self.at += 1  # the {
        while self.peek().text != '}':
            key = self.peek()
            if key.kind == 'end':
                raise SheetError('line %d: %s is not closed' % (opening.line, opening.text))
            self.at += 1
            if key.kind != 'word':
                continue
            name = key.text
            if name == 'id':
                block['id'] = whole(self.value(key)[0])
            elif name == 'name':
                block['name'] = self.value(key)[0].strip('"')
            elif name == 'rect':
                block['pictures'] = 'rect = ' + numbers(whole(v) for v in self.list(key, 4)[:4])
            elif name == 'AnimationData' and self.peek().text == '{':
                frames = self.animation()
                block['pictures'] = 'frames = [\n  ' + ',\n  '.join(frames) + ',\n]' if frames else None
            elif name == 'render':
                keys['render'] = quoted(self.blend(key))
            elif name == 'alpha':
                keys['alpha'] = self.alpha(key)
            elif shot and name == 'delay_id':
                own['id'] = max(-1, whole(self.value(key)[0]))
            elif shot and name == 'delay_color':
                own['color'] = numbers(self.color(key))
            elif shot and name == 'delay_render':
                own['render'] = quoted(self.blend(key))
            elif shot and name == 'angular_velocity':
                values = self.value(key)
                if self.random and len(values) == 2:
                    keys[name] = '{ min = %s, max = %s }' % tuple(number(v) for v in values)
                elif not self.random:
                    keys[name] = number(values[0])
            elif shot and name == 'fixed_angle':
                keys[name] = self.boolean(key)
            elif shot and name == 'collision':
                v = [number(x) for x in self.value(key)]
                if len(v) == 3:
                    hits.append('{ circle = %s, at = [%s, %s] }' % tuple(v))
                else:
                    if len(v) != 1:
                        self.warn(key.line, 'collision has 1 or 3 numbers: the old engine made this a circle of no size')
                    hits.append('{ circle = %s }' % (v[0] if len(v) == 1 else '0'))
            elif shot and name == 'collision_capsule':
                v = [number(x) for x in self.list(key, 5)]
                hits.append('{ capsule = %s, from = [%s, %s], to = [%s, %s] }' % tuple(v[:5]))
            elif shot and name == 'collision_rect':
                v = [number(x) for x in self.list(key, 2)]
                area = 'rect = [%s, %s]' % (v[0], v[1])
                if len(v) >= 4:
                    area += ', at = [%s, %s]' % (v[2], v[3])
                if len(v) >= 5:
                    area += ', angle = ' + v[4]
                if len(v) >= 6:
                    area += ', corner = ' + v[5]
                hits.append('{ ' + area + ' }')
            elif not shot and name == 'out':
                keys[name] = numbers(whole(v) for v in self.list(key, 4)[:4])
            elif not shot and name == 'out_color':
                keys[name] = numbers(self.color(key))
            elif not shot and name in ('scale', 'out_y', 'out_from'):
                keys[name] = number(self.value(key)[0])
            elif not shot and name in ('add_score', 'score_text', 'get_event'):
                keys[name] = self.boolean(key)
            elif not shot and name in ('start_move', 'on_player_down'):
                word = self.value(key)[0]
                if word not in (MOVES if name == 'start_move' else ('keep', 'award')):
                    raise SheetError('line %d: %s = %s is not known' % (key.line, name, word))
                keys[name] = quoted(word)
            elif not shot and name == 'bonus_score':
                v = [number(x) for x in self.list(key, 1)]
                keys[name] = '{ base = %s }' % v[0] if len(v) == 1 else '{ base = %s, per_graze = %s }' % tuple(v[:2])
            else:
                self.skip(key, opening.text)
        block['end'] = self.peek().line
        self.at += 1

        if block['id'] is None or block['id'] < 0 and (shot or block['id'] not in BUILT_IN_ITEMS):
            self.warn(opening.line, 'this %s has no id the engine takes, and was skipped: left out' % opening.text)
            return None
        if block['pictures'] is None:
            self.warn(opening.line, '%s %d has no picture: left out' % (opening.text, block['id']))
            return None
        if hits:
            keys['collision'] = '[ ' + hits[0] + ' ]' if len(hits) == 1 else '[\n  ' + ',\n  '.join(hits) + ',\n]'
        block['keys'], block['delay'] = keys, own
        return block

    # ---- Writing

    def convert(self):
        """The TOML text, or None if this is no sheet."""
        openings = [t.text for i, t in enumerate(self.tokens[:-1])
                    if t.text in ('ShotData', 'ItemData') and self.tokens[i + 1].text == '{']
        if not openings:
            return None
        if len(set(openings)) > 1:
            raise SheetError('the sheet has both ShotData and ItemData blocks')
        opening = openings[0]
        kind = 'shot' if opening == 'ShotData' else 'item'

        image, image_line, delay, first_delay, blocks = None, 0, {}, None, {}
        while self.at < len(self.tokens):
            key = self.peek()
            self.at += 1
            if key.kind != 'word' or key.text in ('UserShotData', 'UserItemData', 'PlayerShotData'):
                continue
            if key.text == opening and self.peek().text == '{':
                if first_delay is None:
                    first_delay = dict(delay)
                block = self.block(key, delay)
                if block:
                    if block['id'] in blocks:
                        old = blocks.pop(block['id'])
                        self.warn(old['line'], 'the id %d is given again at line %d, and the later one counts: left out'
                                  % (block['id'], block['line']))
                    blocks[block['id']] = block
            elif key.text == kind + '_image':
                image, image_line = self.value(key)[0], key.line
                if not image.startswith('"'):
                    raise SheetError('line %d: %s is not in quotes' % (key.line, key.text))
                image = re.sub(r'\\(["\\])', r'\1', image[1:-1]).replace('\\', '/')
            elif kind == 'shot' and key.text == 'delay_id':
                delay['id'] = max(-1, whole(self.value(key)[0]))
            elif kind == 'shot' and key.text == 'delay_color':
                delay['color'] = numbers(self.color(key))
            elif self.peek().text in ('=', '{'):
                self.skip(key, 'the sheet')
        if not image:
            raise SheetError('the sheet names no picture (%s_image)' % kind)
        if not blocks:
            raise SheetError('no %s block of the sheet can be used' % opening)

        # What was set after a block did not count for it but did for the sheets loaded later: only the first setting can be the
        # new sheet's own, the rest is written on the shots
        first_delay = first_delay or {}
        if delay != first_delay:
            self.warn(1, 'delay_id or delay_color changes between the blocks: each shot now has its own. Sheets loaded after this '
                         'one that name none get the first setting instead of the last')

        lines = []
        blocks = sorted(blocks.values(), key=lambda b: b['line'])
        head = min(image_line, blocks[0]['line'])
        self.write_comments(lines, 0, head)
        if lines:
            lines.append('')
        lines.append('image = ' + quoted(image))
        if first_delay:
            lines.append('delay = ' + self.delay_table(first_delay))

        names = {}
        previous = head - 1
        for block in blocks:
            lines.append('')
            self.write_comments(lines, previous, block['end'])
            previous = block['end'] - 1
            lines.append('[%s.%s]' % (kind, self.block_name(block, names)))
            if block['name'] is not None:
                lines.append('id = %d' % block['id'])
            lines.append(block['pictures'])
            keys = block['keys']
            own = {k: v for k, v in block['delay'].items() if first_delay.get(k) != v}
            if own:
                keys['delay'] = self.delay_table(own)
            for key in ('render', 'alpha', 'delay', 'angular_velocity', 'fixed_angle', 'scale', 'out', 'out_color', 'out_y', 'out_from',
                        'start_move', 'add_score', 'score_text', 'get_event', 'on_player_down', 'bonus_score', 'collision'):
                if key in keys:
                    lines.append('%s = %s' % (key, keys[key]))
        end = len(lines)
        self.write_comments(lines, previous, float('inf'))
        if len(lines) > end:
            lines.insert(end, '')

        text = '\n'.join(lines) + '\n'
        tomllib.loads(text)
        self.warnings.sort()
        return text

    @staticmethod
    def delay_table(delay):
        return '{ ' + ', '.join('%s = %s' % (k, delay[k]) for k in ('id', 'color', 'render') if k in delay) + ' }'

    def block_name(self, block, names):
        name = block['name']
        if name is None:
            return str(block['id'])
        base, count = name, 2
        while name in names:
            name, count = '%s_%d' % (base, count), count + 1
        if name != base:
            self.warn(block['line'], 'the name %s is given twice: this one is now %s' % (base, name))
        names[name] = True
        if re.fullmatch(r'[+-]?\d+', name):  # it would be read as the id
            name = '_' + name
        return name if re.fullmatch(r'[A-Za-z0-9_-]+', name) else quoted(name)

    @staticmethod
    def comment(text):
        text = ''.join(c for c in text if c == '\t' or ord(c) >= 32 and ord(c) != 127).rstrip()
        return '# ' + text if text else '#'

    def write_comments(self, lines, after, before):
        """The comments between two lines of the old sheet that have a line to themselves; those in a block go above it."""
        lines.extend(self.comment(c[1]) for c in self.comments if c[2] and after < c[0] < before)


def convert(text):
    """(TOML text or None if it is no sheet, [(line, warning)])"""
    converter = Converter(text)
    return converter.convert(), converter.warnings


def convert_file(path, force, explicit):
    with open(path, 'rb') as f:
        text = decode(f.read())
    target = os.path.splitext(path)[0] + '.toml'
    try:
        result, warnings = convert(text)
    except SheetError as e:
        print('%s: NOT CONVERTED: %s' % (path, e))
        return False
    if result is None:
        if explicit:
            print('%s: NOT CONVERTED: no ShotData or ItemData block in it' % path)
        return not explicit
    for line, message in warnings:
        print('%s:%d: %s' % (path, line, message))
    if os.path.exists(target) and not force:
        print('%s: NOT CONVERTED: %s is there already (--force overwrites it)' % (path, os.path.basename(target)))
        return False
    with open(target, 'w', encoding='utf-8', newline='\n') as f:
        f.write(result)
    print('%s -> %s' % (path, os.path.basename(target)))
    return True


def main():
    arguments = [a for a in sys.argv[1:] if a != '--force']
    force = '--force' in sys.argv[1:]
    if not arguments or any(a.startswith('-') for a in arguments):
        print(__doc__)
        return 1
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    ok = True
    for argument in arguments:
        if os.path.isdir(argument):
            for folder, _, files in os.walk(argument):
                for name in sorted(files):
                    if name.lower().endswith('.txt'):
                        ok &= convert_file(os.path.join(folder, name), force, False)
        elif os.path.isfile(argument):
            ok &= convert_file(argument, force, True)
        else:
            print('%s: there is no such file' % argument)
            ok = False
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
