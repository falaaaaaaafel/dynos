"""Commands, questions of programmers, Claude and skills are asked one after the other: none may take what belongs to another."""
import unittest
from types import SimpleNamespace

import test_dev
import test_skills
from dynio import daemon

DEV = {"project", "project_run", "machine", "convert"}


def way(said):
    """(the tools that are called, the skill) as the service finds them."""
    steps, _, skill, _ = daemon.Daemon.plan(SimpleNamespace(waits=None, tools=SimpleNamespace(is_app=lambda name: name in test_dev.APPS)), said, None)
    return [tool for tool, _ in steps], skill and skill.name


class Together(unittest.TestCase):
    def test_everything_goes_where_it_belongs(self):
        for (tool, _), *languages in test_dev.ASKED:
            for said in sum(languages, []):
                with self.subTest(said):
                    self.assertEqual(way(said), ([tool], None))
        for line in test_skills.CALLS:
            name, said = line.split(" | ")
            with self.subTest(said):                 # a command of git that has one right answer needs no model
                self.assertIn(way(said), [([], name)] + [(["convert"], None)] * (name == "git-help"))
        for said in test_skills.ORDINARY + list(test_dev.ORDINARY):
            with self.subTest(said):
                self.assertFalse(DEV.union(["claude"]).intersection(way(said)[0]))
        for said in ("ask Claude to write a bash script", "ask Claude to run the tests", "minta Claude perbaiki kode ini", "suruh Claude jelaskan error ini", "give this to Claude"):
            with self.subTest(said):
                self.assertEqual(way(said), (["claude"], None))


if __name__ == "__main__":
    unittest.main()
