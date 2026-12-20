"""Katamari's SMAA, FXAA and upscale hook (the user, 2026-12-18): banjo_renut_composite_after_ps and banjo_renut_ui_follow_ps.

Source checks of the wiring (the rules themselves: tools/tests/composite_after_rule_test.cpp):
  - the two keys exist, empty by default (no other game changes), and read once (init only);
  - the draw summary marks a pair's earlier shader and a final copy; both stay off every fast path, as a composite does;
  - the earlier shader's draw is noted before the composite's test, and the composite needs CompositeAfterOkLocked;
  - the follow runs only after the redirect, gathers the targets again, and its guards (once a frame, another target of the
    composite target's size, format and samples, still at the internal resolution);
  - the follow target is a UI target everywhere the others are (lookups, retire, the frame's end, memory, generations);
  - Katamari's built-in settings hook its copy shader, after its depth-of-field composite, with the final copy following.
Run: python tools/tests/katamari_composite_hook_test.py
"""
import os
import re
import tomllib
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GPU = ('app', 'src', 'renut_engine', 'gpu')


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding='utf-8', newline='') as f:
        return f.read().replace('\r\n', '\n')


class TestKeys(unittest.TestCase):
    def test_keys_empty_and_init_only(self):
        s = read(*GPU, 'banjo_renut_tuning.cpp')
        for key in ('banjo_renut_composite_after_ps', 'banjo_renut_ui_follow_ps'):
            i = s.index('REXCVAR_DEFINE_STRING(%s, "",' % key)
            self.assertIn('.lifecycle(rex::cvar::Lifecycle::kInitOnly);', s[i:i + 900], key)


class TestDraw(unittest.TestCase):
    def setUp(self):
        self.s = read(*GPU, 'render', 'draw.cpp')

    def test_summary(self):
        self.assertIn('g.composite_earlier = r.pixel() && CompositeEarlierPs(r.hash);', self.s)
        self.assertIn('g.ui_follow = r.pixel() && UiFollowPs(r.hash);', self.s)
        h = read(*GPU, 'guest', 'resources.h')
        self.assertIn('bool composite_earlier = false;', h)
        self.assertIn('bool ui_follow = false;', h)

    def test_fast_paths(self):
        # every place a composite is kept off a fast path names the two new flags too
        n = len(re.findall(r'DrawSummaryOf\(\*(?:device_)?ps\)\.composite \|\| DrawSummaryOf\(\*(?:device_)?ps\)\.composite_earlier \|\|\s*\n?\s*DrawSummaryOf\(\*(?:device_)?ps\)\.ui_follow', self.s))
        self.assertEqual(n, 3)
        self.assertNotIn('!(device_ps && DrawSummaryOf(*device_ps).composite) &&', self.s)
        self.assertNotIn('&& !(ps && DrawSummaryOf(*ps).composite);', self.s)

    def test_note_then_test(self):
        i = self.s.index('NoteCompositeEarlierLocked(ps->hash);')
        j = self.s.index('CompositeTarget(targets.colors[0]) && CompositeAfterOkLocked(ps->hash)) {')
        self.assertLess(i, j)

    def test_follow_in_the_draw(self):
        m = re.search(r'if \(ps && DrawSummaryOf\(\*ps\)\.ui_follow && targets\.color_count >= 1 && '
                      r'FollowUiLocked\(targets\.colors\[0\]\)\) \{\n\s+Targets made;\n\s+if \(GatherTargets\(device, made\)\)\n'
                      r'\s+targets = made;\n\s+g_targets_reuse\.seq = 0;', self.s)
        self.assertIsNotNone(m)
        # before the depth target is matched to the colour target's scale
        self.assertLess(m.start(), self.s.index('DropSmallerDepth(device, targets, vs->hash'))


class TestSurfaces(unittest.TestCase):
    def setUp(self):
        self.s = read(*GPU, 'render', 'surfaces.cpp')

    def test_guards(self):
        i = self.s.index('bool FollowUiLocked(HostSurface *target) {')
        body = self.s[i:i + 2500]
        for guard in ('!g_ui.redirect', 'g_ui_follow.redirect', 'target == scene', 'target == g_ui.surface.get()',
                      'target->depth', '!target->texture', 'target->scale == g_ui_scale', 'target->width != scene->width',
                      'target->height != scene->height', 'target->format != scene->format', 'target->samples != scene->samples',
                      'if (!ui || !ui->texture)\n    return false;'):
            self.assertIn(guard, body, guard)

    def test_everywhere_the_others_are(self):
        self.assertEqual(self.s.count('{&g_ui, &g_ui_depth, &g_ui_follow}'), 4)  # retire, frame end, generations, memory
        self.assertNotIn('{&g_ui, &g_ui_depth}', self.s)
        self.assertEqual(self.s.count('g_ui_follow.redirect && '), 2)  # both lookups (the memo and the slow one)
        self.assertIn('surface.get() == g_ui_follow.scene', self.s)  # the idle retire keeps it


class TestSmaa(unittest.TestCase):
    def test_parsers_do_not_throw(self):
        s = read(*GPU, 'render', 'smaa.cpp')
        self.assertIn('ParseCompositeAfterPairs(banjo::renut_gpu::CompositeAfterPsList(), &bad)', s)
        self.assertIn('ParseHashList(banjo::renut_gpu::UiFollowPsList(), &bad)', s)
        self.assertIn('c.pairs.empty() || banjo::renut_gpu::CompositeAfterOk(', s)


class TestKatamari(unittest.TestCase):
    def test_settings(self):
        with open(os.path.join(ROOT, 'app', 'katamari_switch_defaults.toml'), 'rb') as f:
            d = tomllib.load(f)
        self.assertEqual(d['banjo_renut_smaa_after_ps'], '1A1FE07D0DD2A67A')
        self.assertEqual(d['banjo_renut_composite_after_ps'], '1A1FE07D0DD2A67A:464A90A8C7EB2388')
        self.assertEqual(d['banjo_renut_ui_follow_ps'], '1A1FE07D0DD2A67A')
        self.assertTrue(d['banjo_renut_smaa'])


if __name__ == '__main__':
    unittest.main()
