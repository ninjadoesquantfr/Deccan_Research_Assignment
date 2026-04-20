#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <unordered_map>
using namespace std;
// ─────────────────────────── message structs ────────────────────────────────
// all of this was provided
struct new_order
{
    uint64_t order_id;
    char     side;       // 'B' = Buy, 'S' = Sell
    int32_t  price;
    uint32_t quantity;
};
//note-we cant change side so b stays b and s stays s
struct change_order
{
    uint64_t order_id;
    int32_t  new_price;
    uint32_t new_quantity;
};

struct cancel_order
{
    uint64_t order_id;
};

// ─────────────────────────── OrderBook ──────────────────────────────────────

class OrderBook
{
public:
    void OnNewOrder(const new_order& order);
    void OnChangeOrder(const change_order& order);
    void OnCancelOrder(const cancel_order& order);
    void Print() const;

private:
    // Full details of every live order, keyed by order_id.
    // This is the source of truth we need when changing or cancelling an order:
    // we must know the original side / price to decrement the right level.
    //so basically
    struct OrderEntry
    {
        char     side;
        int32_t  price;
        uint32_t quantity;
    };

    // Aggregated price levels.
    //   buy_levels  – highest price first  (greater)
    //   sell_levels – lowest price first   (default less)
    using BuyLevels  = map<int32_t, uint64_t, greater<int32_t>>;
    using SellLevels = map<int32_t, uint64_t>;

    unordered_map<uint64_t, OrderEntry> order_map_;
    BuyLevels                                buy_levels_;
    SellLevels                               sell_levels_;

    // ── helpers ──────────────────────────────────────────────────────────────

    // Add `qty` to the correct side/price level.
    void add_to_level(char side, int32_t price, uint32_t qty);

    // Remove `qty` from the correct side/price level.
    // Erases the price level entirely when its aggregate reaches zero.
    void remove_from_level(char side, int32_t price, uint32_t qty);
};

// ─────────────────────────── private helpers ────────────────────────────────

void OrderBook::add_to_level(char side, int32_t price, uint32_t qty)
{
    if (side == 'B')
        buy_levels_[price] += qty;
    else
        sell_levels_[price] += qty;
}

void OrderBook::remove_from_level(char side, int32_t price, uint32_t qty)
{
    if (side == 'B')
    {
        auto it = buy_levels_.find(price);
        if (it == buy_levels_.end()) return;          // defensive: level missing

        it->second -= qty;
        if (it->second == 0)
            buy_levels_.erase(it);
    }
    else
    {
        auto it = sell_levels_.find(price);
        if (it == sell_levels_.end()) return;

        it->second -= qty;
        if (it->second == 0)
            sell_levels_.erase(it);
    }
}

// ─────────────────────────── public interface ────────────────────────────────

void OrderBook::OnNewOrder(const new_order& order)
{
    //for duplicates
    if (order_map_.count(order.order_id))
        return;

    //useless orders
    if (order.quantity == 0)
        return;

    order_map_[order.order_id] = { order.side, order.price, order.quantity };
    add_to_level(order.side, order.price, order.quantity);
}

void OrderBook::OnChangeOrder(const change_order& order)
{
    auto it = order_map_.find(order.order_id);
    if (it == order_map_.end())
        return;   // unknown order – ignore

    OrderEntry& entry = it->second;

    // Remove the old contribution from its price level.
    remove_from_level(entry.side, entry.price, entry.quantity);

    if (order.new_quantity == 0)
    {
        // A change to zero quantity is effectively a cancel.
        order_map_.erase(it);
        return;
    }

    // Update stored details and add the new contribution.
    // Note: the side never changes on a change_order; only price and quantity.
    entry.price    = order.new_price;
    entry.quantity = order.new_quantity;
    add_to_level(entry.side, entry.price, entry.quantity);
}

void OrderBook::OnCancelOrder(const cancel_order& order)
{
    auto it = order_map_.find(order.order_id);
    if (it == order_map_.end())
        return;   // unknown order – ignore

    const OrderEntry& entry = it->second;
    remove_from_level(entry.side, entry.price, entry.quantity);
    order_map_.erase(it);
}

void OrderBook::Print() const
{
 printf("Buys\n");
 printf("%-10s %s\n", "Price", "Quantity");
    for (const auto& [price, qty] : buy_levels_)
     printf("%-10d %llu\n", price, static_cast<unsigned long long>(qty));

 printf("\nSells\n");
 printf("%-10s %s\n", "Price", "Quantity");
    for (const auto& [price, qty] : sell_levels_)
     printf("%-10d %llu\n", price, static_cast<unsigned long long>(qty));
}

// ─────────────────────────── tests ──────────────────────────────────────────

int main()
{
    // ── basic aggregation ───────────────────────────────────────────────────
    {
     printf("=== Test 1: Basic aggregation ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 10000});
        book.OnNewOrder({2, 'B',  99,  1000});
        book.OnNewOrder({3, 'B',  99,  1000});   // same price → aggregated
        book.OnNewOrder({4, 'S', 102,  7000});
        book.OnNewOrder({5, 'S', 103,  2000});
        book.OnNewOrder({6, 'S', 104,  9000});
        book.Print();
        // Expected: Buy 100=10000, 99=2000 | Sell 102=7000, 103=2000, 104=9000
     printf("\n");
    }

    // ── change price ────────────────────────────────────────────────────────
    {
     printf("=== Test 2: Change order – price shift ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100,  500});
        book.OnNewOrder({2, 'B', 100,  500});
        book.OnChangeOrder({1, 101, 500});       // move order 1 from 100 → 101
        book.Print();
        // Expected: Buy 101=500, 100=500
     printf("\n");
    }

    // ── change quantity ─────────────────────────────────────────────────────
    {
     printf("=== Test 3: Change order – quantity change ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 1000});
        book.OnChangeOrder({1, 100, 400});       // same price, lower qty
        book.Print();
        // Expected: Buy 100=400
     printf("\n");
    }

    // ── change to zero qty = implicit cancel ────────────────────────────────
    {
     printf("=== Test 4: Change quantity to zero = implicit cancel ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 1000});
        book.OnNewOrder({2, 'B', 100,  500});
        book.OnChangeOrder({1, 100, 0});         // should remove order 1 only
        book.Print();
        // Expected: Buy 100=500
     printf("\n");
    }

    // ── cancel ──────────────────────────────────────────────────────────────
    {
     printf("=== Test 5: Cancel order ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 1000});
        book.OnNewOrder({2, 'S', 102, 2000});
        book.OnCancelOrder({1});
        book.Print();
        // Expected: Buys empty | Sell 102=2000
     printf("\n");
    }

    // ── cancel last order at price level removes level ──────────────────────
    {
     printf("=== Test 6: Cancel removes empty price level ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 500});
        book.OnNewOrder({2, 'B',  99, 300});
        book.OnCancelOrder({1});
        book.Print();
        // Expected: Buy 99=300 (level 100 gone)
     printf("\n");
    }

    // ── no-op edge cases ────────────────────────────────────────────────────
    {
     printf("=== Test 7: No-ops (cancel / change unknown order id) ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 1000});
        book.OnCancelOrder({999});               // unknown – should not crash
        book.OnChangeOrder({999, 50, 200});      // unknown – should not crash
        book.OnNewOrder({1, 'B', 200, 9999});    // duplicate id – should be ignored
        book.Print();
        // Expected: Buy 100=1000 (unchanged)
     printf("\n");
    }

    // ── negative / zero quantity on new order ───────────────────────────────
    {
     printf("=== Test 8: Zero quantity new order ignored ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'B', 100, 0});       // should not appear in book
        book.OnNewOrder({2, 'S', 102, 500});
        book.Print();
        // Expected: Buys empty | Sell 102=500
     printf("\n");
    }

    // ── price change on sell side ────────────────────────────────────────────
    {
     printf("=== Test 9: Change price on sell side ===\n");
        OrderBook book;
        book.OnNewOrder({1, 'S', 105, 1000});
        book.OnNewOrder({2, 'S', 105,  500});
        book.OnChangeOrder({1, 106, 1000});      // move to 106
        book.Print();
        // Expected: Sell 105=500, 106=1000
     printf("\n");
    }

    // ── mixed buys and sells after several operations ────────────────────────
    {
     printf("=== Test 10: Mixed operations ===\n");
        OrderBook book;
        book.OnNewOrder({1,  'B', 100, 2000});
        book.OnNewOrder({2,  'B',  99, 1000});
        book.OnNewOrder({3,  'S', 101, 3000});
        book.OnNewOrder({4,  'S', 102, 1500});
        book.OnChangeOrder({2, 100, 500});       // move buy from 99 → 100
        book.OnCancelOrder({3});                 // remove cheapest sell
        book.OnNewOrder({5, 'S', 101,  800});    // re-add at 101
        book.Print();
        // Expected: Buy 100=2500 | Sell 101=800, 102=1500
     printf("\n");
    }

    return 0;
}