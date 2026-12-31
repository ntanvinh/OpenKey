"""Typing with the other input types and code tables"""
from e2e import *

VNI = [("tie61ng Vie65t ", "tiếng Việt "), ("d9u7o7ng2 ", "đường "), ("Nguye64n Va8n ", "Nguyễn Văn ")]

target = Target()
settings(vInputType=1)
for source, want in VNI:
    check("vni %r" % source, target.types(source), want)
settings(vInputType=2)
check("simple telex", target.types("tieengs w "), "tiếng w ")
settings(vInputType=3)
check("simple telex 2", target.types("tieengs "), "tiếng ")

settings(vCodeTable=1)
check("TCVN3", target.types("tieengs Vieetj "), "ti\u00d5ng Vi\u00d6t ")
settings(vCodeTable=2)
check("VNI Windows", target.types("tieengs Vieetj "), "tie\u00e1ng Vie\u00e4t ")
target.clear(); typed("tieengs"); keys("BackSpace", "BackSpace", "BackSpace"); time.sleep(.2)
check("VNI Windows: backspace takes a letter and its mark", target.read(), "ti")
settings(vCodeTable=3)
check("Unicode compound", target.types("tieengs Vieetj "), "ti\u00ea\u0301ng Vi\u00ea\u0323t ")
settings(vCodeTable=4)
check("CP 1258", target.types("tieengs "), "ti\u00ea\u00ecng ")

target.close()
finish()
