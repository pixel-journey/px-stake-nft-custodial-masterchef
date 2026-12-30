# Weighted stake rewards (acc-per-share)

> **Domain:** custodial NFT stake + emission math  
> **Sources:** [SOURCES.md](SOURCES.md)  
> **Catalog:** `px-contract-examples-vault` (private; not this public course)

**Goal:** MasterChef-style **acc-per-share** emission: harvested plus still-pending equals `elapsed * rewardPerSec`. Deposit/withdraw harvest on the old weight first.

Five empty seconds at reward `10` add nothing to the index. A later one-second stake claims `10`, not `60`. One third plus two thirds is `9999` bps, not `10000`. [EMPTY-SECONDS.md](EMPTY-SECONDS.md).

**Code under test:** `npm test` (unit + composition + unsigned claim client). Pure accounting — no wasm in this repo.

**Build record, not this course:** a private compiler tree `pxchef` exists and is **not deployed**. It does not custody NFTs or transfer rewards. The course is `npm test` in this repository.

## Learning materials

| Doc | Role |
| --- | --- |
| [EDUCATION.md](EDUCATION.md) | Beginner → masterclass |
| [WORKED-EXAMPLES.md](WORKED-EXAMPLES.md) | Single/multi staker, harvest-on-deposit |
| [TIPS.md](TIPS.md) | Accrue order, custody wording |
| [SECURITY.md](SECURITY.md) | Owner checks and overflow |
| [SOURCES.md](SOURCES.md) | Official + pxchef |

## What is true (executed)

- Empty pool moves the clock and does not divide.
- Equal weights split emission; second claim at same time pays 0.
- Deposit/withdraw harvest pending on old weight first.
- Full withdraw clears weight; remaining staker takes next emission.
- `client/claim-action.ts` is unsigned; does not broadcast.

```bash
npm test
```

MIT — Pixel Journey


## C++ Smart Contract (`contracts/src/px_nft_masterchef.cpp`)

This repository now includes a compiling Antelope / WAX C++17 contract (`px_nft_masterchef`) built deterministically in CI via `waxteam/cdt:v5.0.3wax02-v4.1.0`.

- **Status**: Educational example — not deployed on WAX mainnet and not audited.

### Actions & Invariants

- `configure(reward_contract, reward_symbol, reward_per_sec)`: Accrues existing emissions first, then updates pool parameters.
- `on_token_transfer`: Accepts reward-reserve funding (`memo == "fund"`) only when `get_first_receiver() == pool.reward_contract`.
- `on_nft_transfer` (`[[eosio::on_notify("atomicassets::transfer")]]`): Enforces the **anti-double-stake invariant** (`stakednfts.find(asset_id) == end()`), harvests accrued rewards on the old weight first, records each NFT with a `by_owner` secondary index, and updates `reward_debt`.
- `claim(owner)`: Pays pending + newly accrued rewards capped by `reward_reserve`.
- `unstake(owner, asset_ids)`: Harvests first, verifies ownership of every `asset_id`, erases rows to reclaim RAM, and returns the NFTs via inline `atomicassets::transfer`.

### Common Misconceptions

- **"You can update a user's weight and recalculate `reward_debt` without harvesting first."** False. Skipping harvest before changing weight either forfeits accrued rewards or lets a user backdate new weight onto past emissions.
- **"Storing `__uint128_t` directly in a table works in every ABI serializer."** Splitting `acc_per_share` into `acc_per_share_lo` and `acc_per_share_hi` (`uint64_t`) keeps the generated ABI portable across all Antelope RPC clients while doing full 128-bit math in memory.

### Security & Risks

- **Custodial risk**: Staked NFTs live in the contract's `atomicassets` inventory until `unstake` is called. Always document custody clearly and avoid locking `unstake` behind `paused` so users can exit even during an emergency pause.
- **Unfunded reserve**: Emissions accrue by wall-clock time; `claim` checks `reward_reserve >= total_due` so rewards never overdraw unrelated balances.

### Read More

- [WAX Developer Docs — AtomicAssets](https://docs.wax.io/build/dapp-development/wax-cdt/)
- [Antelope Multi-Index Secondary Indexes](https://docs.antelope.io/)
