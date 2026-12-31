#!/usr/bin/env python3
"""The program the tests type into: a GTK window with the kinds of fields there are. What is in them is written to a file after each change."""
import json, os, sys
import gi
gi.require_version("Gtk", "3.0")
from gi.repository import Gtk, GLib

OUT = os.environ.get("VOK_TARGET", "/tmp/vok-e2e/target.json")
window = Gtk.Window(title="Đích gõ thử")
window.set_wmclass("vok-target", sys.argv[1] if len(sys.argv) > 1 else "Vok-target")
window.set_default_size(700, 420)
window.connect("destroy", Gtk.main_quit)
column = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8, margin=12)
window.add(column)
view = Gtk.TextView(wrap_mode=Gtk.WrapMode.WORD_CHAR)
buffer = view.get_buffer()
column.pack_start(view, True, True, 0)
fields = {}
for name, purpose in (("entry", Gtk.InputPurpose.FREE_FORM), ("url", Gtk.InputPurpose.URL), ("password", Gtk.InputPurpose.PASSWORD)):
    entry = Gtk.Entry(input_purpose=purpose, placeholder_text=name)
    if name == "password":
        entry.set_visibility(False)
    column.pack_start(entry, False, False, 0)
    fields[name] = entry


def save(*_):
    data = {name: entry.get_text() for name, entry in fields.items()}
    data["text"] = buffer.get_text(buffer.get_start_iter(), buffer.get_end_iter(), True)
    data["focus"] = "text" if view.has_focus() else next((n for n, e in fields.items() if e.has_focus()), "")
    with open(OUT + ".new", "w") as f:
        json.dump(data, f)
    os.rename(OUT + ".new", OUT)
    return True


buffer.connect("changed", save)
for entry in fields.values():
    entry.connect("changed", save)
GLib.timeout_add(50, save)
window.show_all()
Gtk.main()
