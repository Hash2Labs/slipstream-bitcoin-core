#!/usr/bin/env python3
# Copyright (c) 2024-present The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test -whitelistonlyrelay option.

Test that transactions are only relayed to peers with the 'relay'
permission when -whitelistonlyrelay is enabled.
"""

import time

from test_framework.messages import MSG_TX, MSG_WTX
from test_framework.p2p import P2PInterface
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal, p2p_port
from test_framework.wallet import MiniWallet


class P2PWhitelistOnlyRelay(BitcoinTestFramework):
    def set_test_params(self):
        self.num_nodes = 3
        # Prevent framework from auto-adding -bind=127.0.0.1 so we can
        # control our own bind + whitebind ports.
        self.bind_to_localhost_only = False
        self.extra_args = [[], [], []]

    def run_test(self):
        self.miniwallet = MiniWallet(self.nodes[0])

        self.log.info("Restart node 0 with -whitelistonlyrelay and a whitebind port")

        # Node 0 listens on its default P2P port (normal) and a custom port
        # that grants the 'relay' permission to anyone who connects to it.
        whitelisted_port = p2p_port(0) + 1000
        self.restart_node(0, extra_args=[
            "-whitelistonlyrelay",
            f"-bind=127.0.0.1:{p2p_port(0)}",
            f"-whitebind=relay@127.0.0.1:{whitelisted_port}",
        ])

        # The framework disconnects p2ps on restart but we have none

        self.log.info("Connect node 1 to node 0's whitelisted port")
        self.nodes[1].addnode(f"127.0.0.1:{whitelisted_port}", "onetry")

        self.log.info("Connect node 2 to node 0's normal port")
        self.nodes[2].addnode(f"127.0.0.1:{p2p_port(0)}", "onetry")
        z
        # Wait for version handshake to complete on both peers before submitting tx.
        self.wait_until(lambda: len(self.nodes[0].getpeerinfo()) == 2 and all(p.get('relaytxes') for p in self.nodes[0].getpeerinfo()))

        # Verify permissions from node 0's perspective
        peerinfo = self.nodes[0].getpeerinfo()
        assert_equal(len(peerinfo), 2)

        whitelisted_peer = [p for p in peerinfo if p['permissions'] == ['relay']][0]
        normal_peer = [p for p in peerinfo if p['permissions'] == []][0]
        self.log.info(f"Whitelisted peer id={whitelisted_peer['id']} port={whitelisted_peer['addr']} "
                     f"permissions={whitelisted_peer['permissions']}")
        self.log.info(f"Normal peer id={normal_peer['id']} port={normal_peer['addr']} "
                     f"permissions={normal_peer['permissions']}")

        self.log.info("Submit a transaction to node 0")
        tx = self.miniwallet.create_self_transfer()['tx']
        txid = tx.txid_hex
        self.nodes[0].sendrawtransaction(tx.serialize().hex())

        # Node 0 should have the tx in its mempool
        assert_equal(txid in self.nodes[0].getrawmempool(), True)

        # Both node 1 and node 2 should NOT have the tx yet
        assert_equal(txid in self.nodes[1].getrawmempool(), False)
        assert_equal(txid in self.nodes[2].getrawmempool(), False)

        self.log.info("Wait for whitelisted node 1 to receive the transaction")

        # Inbound periodic relay timer is randomized 0-5s; wait long enough
        # for it to fire and the tx to propagate.
        self.wait_until(lambda: txid in self.nodes[1].getrawmempool(), timeout=30)

        self.log.info("Ensure non-whitelisted node 2 still does not have the transaction")
        assert_equal(txid in self.nodes[2].getrawmempool(), False)

        self.log.info("Restart nodes and test with -whitelistonlyrelay disabled")

        # Clean disconnect first
        self.nodes[1].disconnectnode(address=f"127.0.0.1:{whitelisted_port}")
        self.nodes[2].disconnectnode(address=f"127.0.0.1:{p2p_port(0)}")
        self.wait_until(lambda: len(self.nodes[0].getpeerinfo()) == 0)

        self.restart_node(0, extra_args=[
            f"-bind=127.0.0.1:{p2p_port(0)}",
            f"-whitebind=relay@127.0.0.1:{whitelisted_port}",
        ])

        # Reconnect both nodes and wait for tx relay to be active
        self.nodes[1].addnode(f"127.0.0.1:{whitelisted_port}", "onetry")
        self.nodes[2].addnode(f"127.0.0.1:{p2p_port(0)}", "onetry")
        self.wait_until(lambda: len(self.nodes[0].getpeerinfo()) == 2)
        self.wait_until(lambda: all(p.get('relaytxes') for p in self.nodes[0].getpeerinfo()))

        tx2 = self.miniwallet.create_self_transfer()['tx']
        txid2 = tx2.txid_hex
        self.nodes[0].sendrawtransaction(tx2.serialize().hex())

        self.log.info("With whitelistonlyrelay disabled, both nodes should receive the tx")
        self.wait_until(lambda: txid2 in self.nodes[1].getrawmempool(), timeout=30)
        self.wait_until(lambda: txid2 in self.nodes[2].getrawmempool(), timeout=30)

        self.log.info("All tests passed")


if __name__ == '__main__':
    P2PWhitelistOnlyRelay(__file__).main()
