import { describe, it } from "node:test";
import assert from "node:assert/strict";
import { weightShareBps } from "./chef.ts";

describe("weightShareBps", () => {
  it("weight 25 of 100 is 2500 bps", () => {
    const stake = { owner: "alice", weight: 25n, debt: 0n };
    const pool = { accPerShare: 0n, totalWeight: 100n, rewardPerSec: 1n, lastSec: 0n };
    assert.equal(weightShareBps(stake, pool), 2500n);
  });

  it("empty pool is 0", () => {
    const stake = { owner: "alice", weight: 0n, debt: 0n };
    const pool = { accPerShare: 0n, totalWeight: 0n, rewardPerSec: 1n, lastSec: 0n };
    assert.equal(weightShareBps(stake, pool), 0n);
  });
});
