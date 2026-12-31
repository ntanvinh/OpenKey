"""Typing in a GTK program: input types, code tables, the ways of writing, macros, the switch, giving a word back"""
from e2e import *

TELEX = [("tieengs Vieetj ", "tiếng Việt "), ("dduwowngf ", "đường "), ("Nguyeenx Vawn AA", "Nguyễn Văn Â"), ("hoaf ", "hòa "),
         ("nghieengs", "nghiếng"), ("windows ", "windows "), ("DDAWNGJ ", "ĐẶNG "), ("khoong, cos! ", "không, có! "), ("aas aa a", "ấ â a")]

target = Target()
settings()
for source, want in TELEX:
    check("telex %r" % source, target.types(source), want)
check("telex, fast", target.types("tieengs Vieetj ddeejp lawms ", delay=4), "tiếng Việt đệp lắm ")
target.clear(); typed("tieengs"); keys("BackSpace", "BackSpace"); typed("n "); time.sleep(.2)
check("backspace in a word", target.read(), "tiến ")
target.clear(); typed("vieetj"); keys("Return"); typed("nam"); time.sleep(.2)
check("a new line", target.read(), "việt\nnam")
target.clear(); typed("xin chaof"); keys("Home"); typed("as "); time.sleep(.2)
check("typing in another place", target.read(), "á xin chào")

keys("alt+z"); time.sleep(.3)
check("alt+z: English", target.types("tieengs "), "tieengs ")
check("the switch is saved", setting("vLanguage"), "0")
keys("alt+z"); time.sleep(.3)
check("alt+z: Vietnamese", target.types("tieengs "), "tiếng ")

target.clear(); typed("cos theer"); keys("ctrl+alt+r"); time.sleep(.3)
check("ctrl+alt+r gives the keys back", target.read(), "có theer")

for name, want in (("entry", "tiếng Việt "), ("url", "tiếng Việt "), ("password", "tieengs Vieetj ")):
    target.field(name)
    check("field %s" % name, target.types("tieengs Vieetj ", name), want)
target.field("text")

target.close()
finish()
