"""The built positions, one file each (tools/pose_builder.py serves them; its docstring lists what each takes).

A position is a class (a subclass of common.Scene) registered under its name:

    from . import register
    from .common import Scene

    @register("myposition")
    class MyPosition(Scene): ...

Every module in this folder is imported in sorted name order when the package loads, so a new position needs only its
new file (no list to edit). `common.py` and `common_car.py` hold what the positions share (they register nothing); a
position that builds on another imports it (`from .lotus import Lotus`), which never loops: the shared modules import
nothing of the positions.
"""
import importlib
import pkgutil

SCENES = {}   # name -> the position's class


def register(name):
    """Class decorator: the position `name` (as `pose:<name>` in a scene's description) is this class."""
    def add(cls):
        if name in SCENES and SCENES[name] is not cls:
            raise ValueError("the position '%s' is registered twice (%s, %s)" % (name, SCENES[name].__module__,
                                                                                 cls.__module__))
        SCENES[name] = cls
        return cls
    return add


MODULES = [importlib.import_module("." + info.name, __name__)
           for info in sorted(pkgutil.iter_modules(__path__), key=lambda i: i.name)]
