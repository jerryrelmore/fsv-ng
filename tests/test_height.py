"""Regression tests for the size-based vertical geometry in both modes."""
import math
import unittest
from fsvng.model import Node, block_height, layout
from fsvng.explore import Terrain, STEP_HEIGHT


def file(name, size):
    return Node(name, 'file', size=size, total=size)


def directory(name, children):
    return Node(name, 'dir', children=children, total=sum(c.total for c in children))


class Heights(unittest.TestCase):
    def setUp(self):
        self.small = file('/root/small', 1024)
        self.large = file('/root/large', 1024**3)
        self.empty = file('/root/empty', 0)
        self.nested = directory('/root/sub', [file('/root/sub/mid', 1024**2)])
        self.root = directory('/root', [self.small, self.large, self.empty, self.nested])

    def test_size_order(self):
        sizes = [0, 1, 1024, 1024**2, 1024**3, 1024**4, 2**63-1]
        heights = [block_height(file('/f', size)) for size in sizes]
        self.assertGreater(heights[0], 0)
        self.assertTrue(all(a < b for a, b in zip(heights, heights[1:])))
        self.assertTrue(all(math.isfinite(h) for h in heights))
        self.assertLess(heights[-1], 13)

    def test_directory_curve(self):
        self.assertGreater(block_height(self.root), block_height(self.nested))
        self.assertLess(block_height(Node('/huge', 'dir', total=2**63-1)) + .035, STEP_HEIGHT)
        self.assertGreater(block_height(Node('/empty', 'dir')), 0)

    def test_both_modes(self):
        scenes = [{b.node: b for b in layout(self.root, mode, depth=3).boxes} for mode in ('map','tree')]
        for boxes in scenes:
            self.assertGreater(boxes[self.large].size[1], boxes[self.small].size[1])
            self.assertGreater(boxes[self.small].size[1], boxes[self.empty].size[1])
            self.assertGreater(boxes[self.root].size[1], boxes[self.nested].size[1])
        for n in scenes[0]:
            self.assertEqual(scenes[0][n].size[1], scenes[1][n].size[1])

    def test_nested_map_bases(self):
        for scaling in ('size','uniform'):
            boxes = {b.node:b for b in layout(self.root, 'map', 3, height_scaling=scaling).boxes}
            for parent in (self.root, self.nested):
                p = boxes[parent]
                for child in parent.children:
                    b = boxes[child]
                    self.assertAlmostEqual(b.center[1] - b.size[1]/2, p.center[1] + p.size[1]/2 + .035)

    def test_tree_bases_and_terrain(self):
        for scaling in ('size','uniform'):
            scene = layout(self.root, 'tree', 3, height_scaling=scaling)
            boxes = {b.node:b for b in scene.boxes}
            terrain = Terrain(scene.boxes)
            for parent in (self.root, self.nested):
                p = boxes[parent]
                self.assertAlmostEqual(p.center[1] - p.size[1]/2, 0)
                for child in parent.children:
                    if child.kind == 'dir': continue
                    b = boxes[child]
                    self.assertAlmostEqual(b.center[1] - b.size[1]/2, p.center[1] + p.size[1]/2)
                    self.assertAlmostEqual(terrain.top(b.center[0],b.center[2]), b.center[1]+b.size[1]/2)

    def test_uniform_mode(self):
        for mode in ('map','tree'):
            scene = layout(self.root, mode, 3, height_scaling='uniform')
            self.assertTrue(all(b.size[1] == .42 for b in scene.boxes))
        with self.assertRaises(ValueError):block_height(self.small,'invalid')

    def test_focus_independent_height(self):
        n = self.nested.children[0]
        for mode in ('map','tree'):
            whole = next(b for b in layout(self.root, mode, 3).boxes if b.node is n)
            focused = next(b for b in layout(self.nested, mode, 1).boxes if b.node is n)
            self.assertEqual(whole.size[1], focused.size[1])


if __name__ == '__main__': unittest.main()
