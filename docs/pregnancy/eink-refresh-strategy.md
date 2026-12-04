# BabyWeek refresh strategy

The pregnancy app owns normal refresh. Same-page mutations use partial refresh; full monochrome is used for page changes, entry, rotation, daily rollover, sleep and explicit clean refresh. The retained Dashboard↔Baby exception uses partial and an idle full cleanup after five seconds.

Touch transitions into a full-refreshed page show pressed feedback first. Key focus uses inverted original controls, with no animations. The display layer keeps the original automatic full refresh after its partial-count limit. Failed refresh vetoes sleep and resets the page tracker so the next render is full.

RTC polling does not redraw an unchanged date. Coordinator daily scheduling is 00:01 with a 15-second wake lead. NVS is not written during periodic refresh. Real refresh latency, ghosting, power and wake behavior are unmeasured for this revision.
