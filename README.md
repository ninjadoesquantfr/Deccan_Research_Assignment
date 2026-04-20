# OrderBook Implementation

## Overview
This project implements an Order Book that supports:
- New orders
- Modify orders
- Cancel orders
- Aggregated price levels

## Features
- Buy side sorted descending (highest price first)
- Sell side sorted ascending (lowest price first)
- Aggregation of quantities at same price

## How to Run

```bash
g++ -std=c++17 main.cpp -o orderbook
./orderbook