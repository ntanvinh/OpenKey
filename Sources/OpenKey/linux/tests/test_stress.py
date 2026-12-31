"""The same sentence many times, at several speeds: no letter may be lost or change its place"""
from e2e import *

settings()
target = Target()
SOURCE = "xin chaof vieetj nam, ddaats nuwowcs tuowi ddejp "
WANT = "xin chào việt nam, đất nước tươi đẹp "
for delay, times in ((40, 8), (20, 10), (8, 14), (2, 14)):
    wrong = []
    for _ in range(times):
        target.clear()
        typed(SOURCE, delay)
        got = until(lambda: target.read() if len(target.read()) >= len(WANT) else None, 1.5) or target.read()
        time.sleep(.1)
        got = target.read()
        if got != WANT:
            wrong.append(got)
    check("%d ms between the keys, %d times" % (delay, times), wrong, [])
target.close()
finish()
