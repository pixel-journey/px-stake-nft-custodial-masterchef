#include <eosio/action.hpp>
#include <eosio/asset.hpp>
#include <eosio/eosio.hpp>
#include <eosio/singleton.hpp>
#include <eosio/system.hpp>
#include <string>
#include <tuple>
#include <vector>

using namespace eosio;

/**
 * Educational custodial NFT MasterChef staking contract for WAX / Antelope.
 *
 * Teaches:
 * - __uint128_t MasterChef acc_per_share (scaled by 1e12) for O(1) reward accounting
 * - Anti-double-stake invariant: each AtomicAssets asset_id can exist at most once in stakednfts
 * - Secondary index (by_owner) for querying a staker's custodial NFTs
 * - Strict get_first_receiver() verification for both atomicassets::transfer and reward token funding
 * - Harvest-before-weight-change rule so staking/unstaking never erases or inflates accrued rewards
 * - RAM hygiene: erasing unstaked NFT rows and empty staker rows
 *
 * Educational example — not deployed on mainnet and not audited.
 */
CONTRACT px_nft_masterchef : public contract {
public:
    using contract::contract;

    static constexpr __uint128_t SCALE = 1000000000000ULL; // 1e12

    struct [[eosio::table]] pool_state {
        name reward_contract;
        symbol reward_symbol;
        uint64_t reward_per_sec = 0;
        uint64_t total_weight = 0;
        uint64_t reward_reserve = 0;
        uint32_t last_sec = 0;
        uint64_t acc_per_share_lo = 0;
        uint64_t acc_per_share_hi = 0;
        bool paused = false;

        __uint128_t acc_per_share() const {
            return (static_cast<__uint128_t>(acc_per_share_hi) << 64) | acc_per_share_lo;
        }
        void set_acc_per_share(__uint128_t v) {
            acc_per_share_lo = static_cast<uint64_t>(v);
            acc_per_share_hi = static_cast<uint64_t>(v >> 64);
        }
    };

    struct [[eosio::table]] staker_row {
        name owner;
        uint64_t weight = 0;
        uint64_t reward_debt = 0;
        uint64_t pending_rewards = 0;
        uint32_t staked_count = 0;

        uint64_t primary_key() const { return owner.value; }
    };

    struct [[eosio::table]] staked_nft {
        uint64_t asset_id = 0;
        name owner;
        uint64_t weight = 1;
        uint32_t staked_at = 0;

        uint64_t primary_key() const { return asset_id; }
        uint64_t by_owner() const { return owner.value; }
    };

    using pool_singleton = singleton<"pool"_n, pool_state>;
    using stakers_table = multi_index<"stakers"_n, staker_row>;
    using staked_nfts_table = multi_index<
        "stakednfts"_n,
        staked_nft,
        indexed_by<"byowner"_n, const_mem_fun<staked_nft, uint64_t, &staked_nft::by_owner>>
    >;

    [[eosio::action]]
    void configure(
        const name& reward_contract,
        const symbol& reward_symbol,
        uint64_t reward_per_sec
    ) {
        require_auth(get_self());
        check(is_account(reward_contract), "reward contract does not exist");
        check(reward_symbol.is_valid(), "invalid reward symbol");

        pool_singleton ps(get_self(), get_self().value);
        const uint32_t now = current_time_point().sec_since_epoch();

        if (!ps.exists()) {
            pool_state p{};
            p.reward_contract = reward_contract;
            p.reward_symbol = reward_symbol;
            p.reward_per_sec = reward_per_sec;
            p.last_sec = now;
            ps.set(p, get_self());
        } else {
            auto p = ps.get();
            accrue_pool(p, now);
            p.reward_contract = reward_contract;
            p.reward_symbol = reward_symbol;
            p.reward_per_sec = reward_per_sec;
            ps.set(p, get_self());
        }
    }

    [[eosio::action]]
    void setpaused(bool paused) {
        require_auth(get_self());
        pool_singleton ps(get_self(), get_self().value);
        check(ps.exists(), "pool not configured");
        auto p = ps.get();
        p.paused = paused;
        ps.set(p, get_self());
    }

    // Fund the reward reserve by transferring reward tokens with memo "fund".
    [[eosio::on_notify("*::transfer")]]
    void on_token_transfer(const name& from, const name& to, const asset& quantity, const std::string& memo) {
        if (from == get_self() || to != get_self()) return;
        if (get_first_receiver() == "atomicassets"_n) return;

        pool_singleton ps(get_self(), get_self().value);
        check(ps.exists(), "pool not configured");
        auto p = ps.get();

        check(get_first_receiver() == p.reward_contract, "unexpected reward token contract");
        check(quantity.symbol == p.reward_symbol, "reward symbol mismatch");
        check(quantity.amount > 0, "funding must be positive");
        check(memo == "fund", "memo must be 'fund'");

        const uint64_t amt = static_cast<uint64_t>(quantity.amount);
        check(p.reward_reserve <= static_cast<uint64_t>(asset::max_amount) - amt, "reserve overflow");
        p.reward_reserve += amt;
        ps.set(p, get_self());
    }

    // Stake AtomicAssets NFTs by transferring them to this contract with memo "stake".
    [[eosio::on_notify("atomicassets::transfer")]]
    void on_nft_transfer(
        const name& from,
        const name& to,
        const std::vector<uint64_t>& asset_ids,
        const std::string& memo
    ) {
        if (from == get_self() || to != get_self()) return;
        check(get_first_receiver() == "atomicassets"_n, "invalid nft notification source");
        check(memo == "stake", "memo must be 'stake'");
        check(!asset_ids.empty(), "must transfer at least one asset");
        check(asset_ids.size() <= 20, "batch limit is 20 assets");

        pool_singleton ps(get_self(), get_self().value);
        check(ps.exists(), "pool not configured");
        auto p = ps.get();
        check(!p.paused, "staking is paused");

        const uint32_t now = current_time_point().sec_since_epoch();
        accrue_pool(p, now);

        staked_nfts_table nfts(get_self(), get_self().value);
        uint64_t added_weight = 0;

        for (uint64_t asset_id : asset_ids) {
            // Anti-double-stake invariant: refuse any asset_id already present in the table.
            check(nfts.find(asset_id) == nfts.end(), "asset already staked");
            nfts.emplace(get_self(), [&](auto& row) {
                row.asset_id = asset_id;
                row.owner = from;
                row.weight = 1;
                row.staked_at = now;
            });
            added_weight += 1;
        }

        stakers_table stakers(get_self(), get_self().value);
        auto sit = stakers.find(from.value);
        if (sit == stakers.end()) {
            const uint64_t debt = calc_debt(added_weight, p.acc_per_share());
            stakers.emplace(get_self(), [&](auto& s) {
                s.owner = from;
                s.weight = added_weight;
                s.reward_debt = debt;
                s.pending_rewards = 0;
                s.staked_count = static_cast<uint32_t>(asset_ids.size());
            });
        } else {
            const uint64_t earned = calc_pending(*sit, p.acc_per_share());
            const uint64_t new_weight = sit->weight + added_weight;
            const uint64_t new_debt = calc_debt(new_weight, p.acc_per_share());
            stakers.modify(sit, same_payer, [&](auto& s) {
                s.pending_rewards += earned;
                s.weight = new_weight;
                s.reward_debt = new_debt;
                s.staked_count += static_cast<uint32_t>(asset_ids.size());
            });
        }

        p.total_weight += added_weight;
        ps.set(p, get_self());
    }

    [[eosio::action]]
    void claim(const name& owner) {
        require_auth(owner);

        pool_singleton ps(get_self(), get_self().value);
        check(ps.exists(), "pool not configured");
        auto p = ps.get();

        const uint32_t now = current_time_point().sec_since_epoch();
        accrue_pool(p, now);

        stakers_table stakers(get_self(), get_self().value);
        auto sit = stakers.find(owner.value);
        check(sit != stakers.end(), "no staker record");

        const uint64_t total_due = sit->pending_rewards + calc_pending(*sit, p.acc_per_share());
        check(total_due > 0, "nothing to claim");
        check(p.reward_reserve >= total_due, "insufficient reward reserve");

        p.reward_reserve -= total_due;
        ps.set(p, get_self());

        if (sit->weight == 0) {
            stakers.erase(sit);
        } else {
            const uint64_t new_debt = calc_debt(sit->weight, p.acc_per_share());
            stakers.modify(sit, same_payer, [&](auto& s) {
                s.pending_rewards = 0;
                s.reward_debt = new_debt;
            });
        }

        asset payout{static_cast<int64_t>(total_due), p.reward_symbol};
        action(
            permission_level{get_self(), "active"_n},
            p.reward_contract,
            "transfer"_n,
            std::make_tuple(get_self(), owner, payout, std::string("masterchef reward claim"))
        ).send();
    }

    [[eosio::action]]
    void unstake(const name& owner, const std::vector<uint64_t>& asset_ids) {
        require_auth(owner);
        check(!asset_ids.empty(), "must specify at least one asset");
        check(asset_ids.size() <= 20, "batch limit is 20 assets");

        pool_singleton ps(get_self(), get_self().value);
        check(ps.exists(), "pool not configured");
        auto p = ps.get();

        const uint32_t now = current_time_point().sec_since_epoch();
        accrue_pool(p, now);

        staked_nfts_table nfts(get_self(), get_self().value);
        uint64_t removed_weight = 0;

        for (uint64_t asset_id : asset_ids) {
            auto nit = nfts.find(asset_id);
            check(nit != nfts.end(), "asset not staked");
            check(nit->owner == owner, "caller is not asset owner");
            removed_weight += nit->weight;
            nfts.erase(nit); // RAM hygiene
        }

        stakers_table stakers(get_self(), get_self().value);
        auto sit = stakers.find(owner.value);
        check(sit != stakers.end(), "no staker record");
        check(sit->weight >= removed_weight, "weight underflow");

        // Harvest on old weight BEFORE subtracting removed_weight.
        const uint64_t earned = calc_pending(*sit, p.acc_per_share());
        const uint64_t new_weight = sit->weight - removed_weight;
        const uint64_t new_pending = sit->pending_rewards + earned;

        if (new_weight == 0 && new_pending == 0) {
            stakers.erase(sit);
        } else {
            const uint64_t new_debt = calc_debt(new_weight, p.acc_per_share());
            stakers.modify(sit, same_payer, [&](auto& s) {
                s.weight = new_weight;
                s.pending_rewards = new_pending;
                s.reward_debt = new_debt;
                s.staked_count -= static_cast<uint32_t>(asset_ids.size());
            });
        }

        p.total_weight -= removed_weight;
        ps.set(p, get_self());

        action(
            permission_level{get_self(), "active"_n},
            "atomicassets"_n,
            "transfer"_n,
            std::make_tuple(get_self(), owner, asset_ids, std::string("unstake nft"))
        ).send();
    }

private:
    static void accrue_pool(pool_state& p, uint32_t now) {
        check(now >= p.last_sec, "time went backwards");
        if (p.total_weight == 0 || now == p.last_sec) {
            p.last_sec = now;
            return;
        }
        const uint64_t elapsed = static_cast<uint64_t>(now - p.last_sec);
        const __uint128_t reward = static_cast<__uint128_t>(elapsed) * p.reward_per_sec;
        const __uint128_t delta = (reward * SCALE) / p.total_weight;
        p.set_acc_per_share(p.acc_per_share() + delta);
        p.last_sec = now;
    }

    static uint64_t calc_debt(uint64_t weight, __uint128_t acc) {
        const __uint128_t v = (static_cast<__uint128_t>(weight) * acc) / SCALE;
        check(v <= static_cast<__uint128_t>(asset::max_amount), "debt overflow");
        return static_cast<uint64_t>(v);
    }

    static uint64_t calc_pending(const staker_row& s, __uint128_t acc) {
        const uint64_t accrued = calc_debt(s.weight, acc);
        return accrued > s.reward_debt ? (accrued - s.reward_debt) : 0;
    }
};
