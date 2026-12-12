"""StrictVersion as third_party/uam's meson.build uses it: construction from a dotted string and comparison."""
import re


class StrictVersion:
    def __init__(self, text):
        self.parts = tuple(int(n) for n in re.findall(r"\d+", text))

    def __gt__(self, other):
        return self.parts > other.parts

    def __lt__(self, other):
        return self.parts < other.parts

    def __eq__(self, other):
        return self.parts == other.parts
