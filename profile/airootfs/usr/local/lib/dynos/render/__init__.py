"""dynos-render: exports video as fast as this computer can without losing its quality, and proves it. See cli.py."""


class Trouble(Exception):
    """Something the person who asked should read: one sentence."""


class Missed(Trouble):
    """A way of encoding that does not work here, or does not reach the quality: the next one is tried."""


class Poor(Missed):
    """It works, but not as well as asked. The same encoder does not do better in another way."""
