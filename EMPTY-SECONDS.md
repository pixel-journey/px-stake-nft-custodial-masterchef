# Five empty seconds pay nothing. One third plus two thirds is 9999 bps.

`accrue` moves `lastSec` forward when `totalWeight` is `0`. It does not add to `accPerShare`.

| Second | Weight | `accPerShare` |
| --- | --- | --- |
| 0 to 5 | `0` | stays `0` |
| 5 to 6 | `1` | one second of reward `10` |

A deposit at second `5` can claim `10` at second `6`. It cannot claim the `50` that the rate would have paid during the empty window. Those seconds are gone.

A stake of `1` in a pool of `3` is `3333` bps. A stake of `2` is `6666` bps. The sum is `9999`, not `10000`. The larger stake is not a full share.

This file does not transfer an NFT or a token.
