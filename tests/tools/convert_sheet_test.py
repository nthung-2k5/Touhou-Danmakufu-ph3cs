#!/usr/bin/env python3
"""Tests of tools/convert_sheet.py (run by CTest: convert_sheet)."""
import contextlib
import importlib.util
import io
import os
import tempfile
import tomllib
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = importlib.util.spec_from_file_location('convert_sheet', os.path.join(HERE, '..', '..', 'tools', 'convert_sheet.py'))
convert_sheet = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(convert_sheet)


def converted(text):
    result, warnings = convert_sheet.convert(text)
    return tomllib.loads(result), warnings


class Shots(unittest.TestCase):
    def test_every_key(self):
        sheet, warnings = converted('''#UserShotData
shot_image = "./img/a.png"
delay_id = 0
delay_color = (255, 128, 0)
ShotData {
    id = 1 name = Needle rect = (0, 1, 16, 17) render = ADD alpha=64
    delay_id = 3 delay_color = (1, 2, 3) delay_render = MULTIPLY
    angular_velocity = rand(-3, 3.50) fixed_angle = true
    collision = 16
    collision = (2.5, 1, -2)
    collision_capsule = (3, 0, 0, 0, 18)
    collision_rect = (6, 12)
    collision_rect = (24, 8, 10, 10, 45, 4)
}
ShotData
{
    id = 2
    AnimationData {
        animation_data = (4, 16, 0, 32, 16)
        animation_data = (6, 32, 0, 48, 16)
    }
    angular_velocity = -4
}''')
        self.assertEqual([], warnings)
        self.assertEqual({
            'image': './img/a.png',
            'delay': {'id': 0, 'color': [255, 128, 0]},
            'shot': {
                'Needle': {
                    'id': 1, 'rect': [0, 1, 16, 17], 'render': 'ADD', 'alpha': 64,
                    'delay': {'id': 3, 'color': [1, 2, 3], 'render': 'MULTIPLY'},
                    'angular_velocity': {'min': -3, 'max': 3.5}, 'fixed_angle': True,
                    'collision': [
                        {'circle': 16},
                        {'circle': 2.5, 'at': [1, -2]},
                        {'capsule': 3, 'from': [0, 0], 'to': [0, 18]},
                        {'rect': [6, 12]},
                        {'rect': [24, 8], 'at': [10, 10], 'angle': 45, 'corner': 4},
                    ],
                },
                '2': {
                    'frames': [{'time': 4, 'rect': [16, 0, 32, 16]}, {'time': 6, 'rect': [32, 0, 48, 16]}],
                    'angular_velocity': -4,
                },
            },
        }, sheet)

    def test_a_default_that_changes_halfway_goes_on_the_shots(self):
        sheet, warnings = converted('''shot_image = "a.png"
delay_id = 1
ShotData { id = 1 rect = (0, 0, 1, 1) }
delay_id = 2
delay_color = (9, 9, 9)
ShotData { id = 2 rect = (0, 0, 1, 1) }
ShotData { id = 3 rect = (0, 0, 1, 1) delay_id = 1 }''')
        self.assertEqual({'id': 1}, sheet['delay'])
        self.assertNotIn('delay', sheet['shot']['1'])
        self.assertEqual({'id': 2, 'color': [9, 9, 9]}, sheet['shot']['2']['delay'])
        self.assertEqual({'color': [9, 9, 9]}, sheet['shot']['3']['delay'])
        self.assertEqual(1, len(warnings))

    def test_what_the_old_engine_skipped_is_left_out(self):
        sheet, warnings = converted('''shot_image = "a.png"
sound = "x.wav"
ShotData { id = 1 rect = (0, 0, 1, 1) }
ShotData { id = 1 rect = (0.9, 0, 2, 2) colision = (3) render = GLOW }
ShotData { rect = (0, 0, 1, 1) }
ShotData { id = 5 }''')
        self.assertEqual({'1': {'rect': [0, 0, 2, 2], 'render': 'ALPHA'}}, sheet['shot'])
        self.assertEqual([2, 3, 4, 4, 5, 6], [line for line, _ in warnings])

    def test_names(self):
        sheet, warnings = converted('''shot_image = "a.png"
ShotData { id = 1 name = A rect = (0, 0, 1, 1) }
ShotData { id = 2 name = A rect = (0, 0, 1, 1) }
ShotData { id = 3 name = "12" rect = (0, 0, 1, 1) }
ShotData { id = 4 name = "大弾 1" rect = (0, 0, 1, 1) }''')
        self.assertEqual({'A': 1, 'A_2': 2, '_12': 3, '大弾 1': 4}, {k: v['id'] for k, v in sheet['shot'].items()})
        self.assertEqual(1, len(warnings))

    def test_comments_stay_with_their_block(self):
        result, _ = convert_sheet.convert('''// My shots
shot_image = "a.png" // the picture
// red
ShotData {
    id = 1 // one
    // inside
    rect = (0, 0, 1, 1)
}
/* blue
   ones */
ShotData { id = 2 rect = (0, 0, 1, 1) }
// the end''')
        self.assertEqual('''# My shots

image = "a.png"

# red
# inside
[shot.1]
rect = [0, 0, 1, 1]

# blue
# ones
[shot.2]
rect = [0, 0, 1, 1]

# the end
''', result)


class Items(unittest.TestCase):
    def test_every_key(self):
        sheet, warnings = converted('''#UserItemData
item_image = "./a.png"
ItemData { id = -65527 name = Bonus rect = (0, 0, 8, 8) scale = 0.75 out = (1, 2, 3, 4) out_color = (300, 0, 1) out_y = 6 out_from = 0
    start_move = TO_PLAYER add_score = false score_text = false get_event = false on_player_down = award bonus_score = (300, 0.25) }
ItemData { id = -5 rect = (0, 0, 8, 8) }''')
        self.assertEqual({'Bonus': {
            'id': -65527, 'rect': [0, 0, 8, 8], 'scale': 0.75, 'out': [1, 2, 3, 4], 'out_color': [255, 0, 1], 'out_y': 6, 'out_from': 0,
            'start_move': 'TO_PLAYER', 'add_score': False, 'score_text': False, 'get_event': False, 'on_player_down': 'award',
            'bonus_score': {'base': 300, 'per_graze': 0.25}}}, sheet['item'])
        self.assertEqual([5], [line for line, _ in warnings])

    def test_an_unknown_word_is_an_error(self):
        with self.assertRaisesRegex(convert_sheet.SheetError, 'line 2: start_move = AWAY'):
            converted('item_image = "a"\nItemData { id = 1 rect = (0, 0, 8, 8) start_move = AWAY }')


class Files(unittest.TestCase):
    SHEET = '// 赤\nshot_image = "a.png"\nShotData { id = 1 rect = (0, 0, 1, 1) }\n'

    def run_on(self, folder, *arguments):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            convert_sheet.sys.argv = ['convert_sheet.py', *arguments, folder]
            return convert_sheet.main(), out.getvalue()

    def test_encodings_folders_and_overwriting(self):
        with tempfile.TemporaryDirectory() as folder:
            for i, encoding in enumerate(('utf-8', 'utf-8-sig', 'utf-16', 'cp932')):
                with open(os.path.join(folder, '%d.txt' % i), 'wb') as f:
                    f.write(self.SHEET.replace('\n', '\r\n').encode(encoding))
            with open(os.path.join(folder, 'readme.txt'), 'w') as f:
                f.write('not a sheet')

            self.assertEqual(0, self.run_on(folder)[0])
            for i in range(4):
                with open(os.path.join(folder, '%d.toml' % i), 'rb') as f:
                    self.assertEqual('# 赤\n\nimage = "a.png"\n\n[shot.1]\nrect = [0, 0, 1, 1]\n', f.read().decode('utf-8'))
            self.assertFalse(os.path.exists(os.path.join(folder, 'readme.toml')))
            self.assertTrue(os.path.exists(os.path.join(folder, '0.txt')))

            target = os.path.join(folder, '0.toml')
            with open(target, 'w') as f:
                f.write('mine')
            code, out = self.run_on(folder)
            self.assertEqual(1, code)
            self.assertIn('--force', out)
            with open(target) as f:
                self.assertEqual('mine', f.read())
            self.assertEqual(0, self.run_on(folder, '--force')[0])


if __name__ == '__main__':
    unittest.main()
