#!/usr/bin/env python3
# Copyright (c) 2024 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the clearmempool RPC.

This test verifies that the clearmempool RPC correctly removes all
transactions from the mempool.
"""

from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import (
    assert_equal,
)
from test_framework.wallet import MiniWallet


class ClearMempoolTest(BitcoinTestFramework):
    def set_test_params(self):
        self.num_nodes = 1

    def run_test(self):
        self.wallet = MiniWallet(self.nodes[0])
        node = self.nodes[0]

        assert_equal(len(node.getrawmempool()), 0)

        result = node.clearmempool()
        assert_equal(result["success"], True)
        assert_equal(len(node.getrawmempool()), 0)

        tx1 = self.wallet.send_self_transfer(from_node=node)
        tx2 = self.wallet.send_self_transfer(from_node=node)
        tx3 = self.wallet.send_self_transfer(from_node=node)

        mempool = node.getrawmempool()
        assert_equal(len(mempool), 3)
        assert tx1["txid"] in mempool
        assert tx2["txid"] in mempool
        assert tx3["txid"] in mempool

        mempool_info_before = node.getmempoolinfo()
        assert_equal(mempool_info_before["size"], 3)

        result = node.clearmempool()
        assert_equal(result["success"], True)

        mempool_after = node.getrawmempool()
        assert_equal(len(mempool_after), 0)

        mempool_info_after = node.getmempoolinfo()
        assert_equal(mempool_info_after["size"], 0)

        self.restart_node(0)
        self.wallet = MiniWallet(self.nodes[0])
        node = self.nodes[0]

        tx = self.wallet.send_self_transfer(from_node=node)
        assert_equal(len(node.getrawmempool()), 1)

        for _ in range(3):
            result = node.clearmempool()
            assert_equal(result["success"], True)
            assert_equal(len(node.getrawmempool()), 0)

        self.log.info("All clearmempool tests passed!")


if __name__ == '__main__':
    ClearMempoolTest(__file__).main()
