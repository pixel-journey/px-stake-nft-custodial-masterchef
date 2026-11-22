# AI handoff — custodial MasterChef

## Agent tooling

```bash
git clone https://github.com/wharfkit/skill.git ~/.claude/skills/wharfkit
# https://github.com/atomicassets/atomic-knowledge — pin commit, AGENTS.md
```

| Source | Role |
| --- | --- |
| [atomicassets-contract](https://github.com/pinknetworkx/atomicassets-contract) | Real custody is transfer; this lab does not send it |
| [eosio.token](https://github.com/eosio/eosio.contracts) | Reward token, not backasset |
| [non-custodial scanner](https://github.com/pixel-journey/px-stake-nft-noncustodial-scanner) | Opposite custody model |

## Non-negotiables

1. **Custodial:** contract holds the NFT. Weight is a bigint stake unit in tests.
2. Accrue **before** every weight change. Deposit mid-stream harvests the old weight first.
3. Empty pool (`totalWeight === 0`) advances `lastSec` and does **not** divide.
4. `SCALE = 10^12`. Pending can floor to 0 (dust) when weight is large vs reward×SCALE.
5. Claim sets **debt** to the current index. Second claim at same timestamp harvests **0**.
6. Time must not go backwards. Oversized reward/acc refuse.
7. v2 removed the old `holders` primitive — do not invent it.
8. Acc-per-share math ports; custody transfer and AA account names are chain-local.

## Prompt seeds

- "Deposit mid-stream — show harvest of old weight before new weight."
- "Empty pool tick — lastSec moves, no division by zero."
- "Second claim same second — pending 0."
- "Contrast with non-custodial scanner (player keeps NFT)."

## Do not

- Claim this lab sends atomicassets::transfer.
- Merge with non-custodial owner scan.
- Use backasset for reward token.
