"""
Sampled 5,000,000 order msgs across 4,589 active symbols
Top 200 symbols cover 97.3% of sampled traffic
"""

import csv
import struct
import sys
from collections import Counter
from pathlib import Path

file_path = Path(sys.argv[1]).resolve()
top_n = int(sys.argv[2]) if len(sys.argv) > 2 else 200
max_order_msgs = int(sys.argv[3]) if len(sys.argv) > 3 else 5_000_000
out_csv = file_path.parent / f"symbols{top_n}.csv"

ORDER_TYPES = frozenset(b"AFECXDUP")

id_to_sym = {}
activity = Counter()
order_msgs = 0

buf = bytearray()
with open(file_path, "rb") as f:
    while order_msgs < max_order_msgs:
        chunk = f.read(8 * 1024 * 1024)
        if not chunk:
            break
        buf.extend(chunk)
        mv = memoryview(buf)
        n = len(mv)
        pos = 0

        while pos + 2 <= n:
            msg_len = (mv[pos] << 8) | mv[pos + 1]
            end = pos + 2 + msg_len
            if end > n:
                break

            if msg_len >= 3:
                mtype = mv[pos + 2]
                locate = (mv[pos + 3] << 8) | mv[pos + 4]
                if mtype == 0x52 and msg_len >= 19:  # 'R' Stock Directory
                    id_to_sym[locate] = bytes(mv[pos + 13 : pos + 21]).decode("ascii").strip()
                elif mtype in ORDER_TYPES:
                    activity[locate] += 1
                    order_msgs += 1
                    if order_msgs >= max_order_msgs:
                        pos = end
                        break
            pos = end

        mv.release()
        del buf[:pos]

top_symbols = [
    (locate, id_to_sym[locate], count)
    for locate, count in activity.most_common(top_n)
    if locate in id_to_sym
]

with open(out_csv, "w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(["stock_locate", "symbol"])
    for locate, sym, _ in top_symbols:
        writer.writerow([locate, sym])

total_counted = sum(activity.values())
top_share = 100.0 * sum(c for _, _, c in top_symbols) / max(1, total_counted)
print(f"Sampled {order_msgs:,} order msgs across {len(activity):,} active symbols")
print(f"Top {len(top_symbols)} symbols cover {top_share:.1f}% of sampled traffic")
print("Top 15:", [(sym, count) for _, sym, count in top_symbols[:15]])
print(f"Wrote {out_csv}")

