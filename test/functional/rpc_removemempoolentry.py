#!/usr/bin/env python3
# Copyright (c) 2024 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the removemempoolentry RPC.

This test verifies that the removemempoolentry RPC correctly removes a
transaction and all of its descendants from the mempool atomically.
"""

from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import (
    assert_equal,
)
from test_framework.wallet import MiniWallet


class RemoveMempoolEntryTest(BitcoinTestFramework):
    def set_test_params(self):
        self.num_nodes = 1

    def run_test(self):
        self.wallet = MiniWallet(self.nodes[0])
        node = self.nodes[0]

        self.log.info("Test removing a non-existent transaction")
        # Try to remove a transaction that doesn't exist
        fake_txid = "0" * 64
        result = node.removemempoolentry(fake_txid)
        assert_equal(result["success"], False)
        assert_equal(result["removed_count"], 0)
        assert_equal(result["removed_txids"], [])

        self.log.info("Test removing a single transaction")
        # Create a single transaction
        tx1 = self.wallet.send_self_transfer(from_node=node)
        assert_equal(len(node.getrawmempool()), 1)
        assert tx1["txid"] in node.getrawmempool()

        # Remove the transaction
        result = node.removemempoolentry(tx1["txid"])
        assert_equal(result["success"], True)
        assert_equal(result["removed_count"], 1)
        assert tx1["txid"] in result["removed_txids"]
        assert_equal(len(node.getrawmempool()), 0)

        self.log.info("Test removing a transaction with a child (descendant)")
        # Create a parent transaction
        parent_tx = self.wallet.send_self_transfer(from_node=node)
        assert_equal(len(node.getrawmempool()), 1)

        # Create a child transaction that spends the parent
        child_tx = self.wallet.send_self_transfer(from_node=node, utxo_to_spend=parent_tx["new_utxo"])
        assert_equal(len(node.getrawmempool()), 2)
        assert parent_tx["txid"] in node.getrawmempool()
        assert child_tx["txid"] in node.getrawmempool()

        # Remove the parent - should also remove the child
        result = node.removemempoolentry(parent_tx["txid"])
        assert_equal(result["success"], True)
        assert_equal(result["removed_count"], 2)
        assert parent_tx["txid"] in result["removed_txids"]
        assert child_tx["txid"] in result["removed_txids"]
        assert_equal(len(node.getrawmempool()), 0)

        self.log.info("Test removing only a child transaction (parent should remain)")
        # Create a parent transaction
        parent_tx = self.wallet.send_self_transfer(from_node=node)
        assert_equal(len(node.getrawmempool()), 1)

        # Create a child transaction that spends the parent
        child_tx = self.wallet.send_self_transfer(from_node=node, utxo_to_spend=parent_tx["new_utxo"])
        assert_equal(len(node.getrawmempool()), 2)

        # Remove only the child - parent should remain
        result = node.removemempoolentry(child_tx["txid"])
        assert_equal(result["success"], True)
        assert_equal(result["removed_count"], 1)
        assert child_tx["txid"] in result["removed_txids"]
        assert_equal(len(node.getrawmempool()), 1)
        assert parent_tx["txid"] in node.getrawmempool()

        # Clean up
        node.removemempoolentry(parent_tx["txid"])
        assert_equal(len(node.getrawmempool()), 0)

        self.log.info("Test removing a transaction in a chain of three")
        # Create grandparent -> parent -> child chain
        grandparent_tx = self.wallet.send_self_transfer(from_node=node)
        parent_tx = self.wallet.send_self_transfer(from_node=node, utxo_to_spend=grandparent_tx["new_utxo"])
        child_tx = self.wallet.send_self_transfer(from_node=node, utxo_to_spend=parent_tx["new_utxo"])
        assert_equal(len(node.getrawmempool()), 3)

        # Remove the parent - should remove parent and child, but not grandparent
        result = node.removemempoolentry(parent_tx["txid"])
        assert_equal(result["success"], True)
        assert_equal(result["removed_count"], 2)
        assert parent_tx["txid"] in result["removed_txids"]
        assert child_tx["txid"] in result["removed_txids"]
        assert grandparent_tx["txid"] not in result["removed_txids"]
        assert_equal(len(node.getrawmempool()), 1)
        assert grandparent_tx["txid"] in node.getrawmempool()

        # Clean up
        node.removemempoolentry(grandparent_tx["txid"])
        assert_equal(len(node.getrawmempool()), 0)

        self.log.info("Test removing from empty mempool")
        result = node.removemempoolentry(fake_txid)
        assert_equal(result["success"], False)
        assert_equal(result["removed_count"], 0)

        self.log.info("All removemempoolentry tests passed!")


if __name__ == '__main__':
    RemoveMempoolEntryTest(__file__).main()
