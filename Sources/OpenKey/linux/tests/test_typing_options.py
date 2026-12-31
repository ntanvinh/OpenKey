"""The underlined way of writing, and the options of the typing engine"""
from e2e import *

TELEX = [("tieengs Vieetj ", "tiếng Việt "), ("dduwowngf ", "đường "), ("Nguyeenx Vawn AA", "Nguyễn Văn Â"), ("hoaf ", "hòa "),
         ("nghieengs", "nghiếng"), ("windows ", "windows "), ("DDAWNGJ ", "ĐẶNG "), ("khoong, cos! ", "không, có! "), ("aas aa a", "ấ â a")]

target = Target()
settings(vAlwaysPreedit=1)
for source, want in TELEX[:6]:
    check("underlined %r" % source, target.types(source + ("" if source.endswith(" ") else " ")), want + ("" if want.endswith(" ") else " "))
target.clear(); typed("tieengs"); keys("BackSpace", "BackSpace"); typed("n "); time.sleep(.2)
check("underlined: backspace", target.read(), "tiến ")

settings(vUseModernOrthography=1)
check("modern orthography", target.types("hoaf thuys "), "hoà thuý ")
settings(vQuickTelex=1)
check("quick telex", target.types("ccaof "), "chào ")
settings(vUpperCaseFirstChar=1)
check("capital after a full stop", target.types("xong. tieeps "), "xong. Tiếp ")
settings(vRestoreIfWrongSpelling=1)
check("a word that is not Vietnamese", target.types("text user "), "text user ")
target.close()
finish()
