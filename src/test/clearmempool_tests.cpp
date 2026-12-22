// Copyright (c) 2024 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <policy/policy.h>
#include <test/util/txmempool.h>
#include <txmempool.h>

#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(clearmempool_tests, TestingSetup)

BOOST_AUTO_TEST_CASE(clearmempool_basic)
{
    // Test that TrimToSize(0) clears all transactions from the mempool
    // This is the underlying mechanism used by the clearmempool RPC

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);
    TestMemPoolEntryHelper entry;

    // Create and add several transactions to the mempool
    CMutableTransaction tx1;
    tx1.vin.resize(1);
    tx1.vin[0].scriptSig = CScript() << OP_1;
    tx1.vout.resize(1);
    tx1.vout[0].scriptPubKey = CScript() << OP_1 << OP_EQUAL;
    tx1.vout[0].nValue = 10 * COIN;
    AddToMempool(pool, entry.Fee(1000LL).FromTx(tx1));

    CMutableTransaction tx2;
    tx2.vin.resize(1);
    tx2.vin[0].scriptSig = CScript() << OP_2;
    tx2.vout.resize(1);
    tx2.vout[0].scriptPubKey = CScript() << OP_2 << OP_EQUAL;
    tx2.vout[0].nValue = 20 * COIN;
    AddToMempool(pool, entry.Fee(2000LL).FromTx(tx2));

    CMutableTransaction tx3;
    tx3.vin.resize(1);
    tx3.vin[0].scriptSig = CScript() << OP_3;
    tx3.vout.resize(1);
    tx3.vout[0].scriptPubKey = CScript() << OP_3 << OP_EQUAL;
    tx3.vout[0].nValue = 30 * COIN;
    AddToMempool(pool, entry.Fee(3000LL).FromTx(tx3));

    // Verify transactions are in the mempool
    BOOST_CHECK_EQUAL(pool.size(), 3U);
    BOOST_CHECK(pool.exists(tx1.GetHash()));
    BOOST_CHECK(pool.exists(tx2.GetHash()));
    BOOST_CHECK(pool.exists(tx3.GetHash()));

    // Clear the mempool using TrimToSize(0) - same as clearmempool RPC
    pool.TrimToSize(0);

    // Verify mempool is empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);
    BOOST_CHECK(!pool.exists(tx1.GetHash()));
    BOOST_CHECK(!pool.exists(tx2.GetHash()));
    BOOST_CHECK(!pool.exists(tx3.GetHash()));
}

BOOST_AUTO_TEST_CASE(clearmempool_empty)
{
    // Test that clearing an already empty mempool works correctly

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);

    // Verify mempool is initially empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);

    // Clear the empty mempool - should not cause any issues
    pool.TrimToSize(0);

    // Verify mempool is still empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);
}

BOOST_AUTO_TEST_CASE(clearmempool_with_descendants)
{
    // Test clearing mempool with parent-child transaction relationships

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);
    TestMemPoolEntryHelper entry;

    // Create parent transaction
    CMutableTransaction txParent;
    txParent.vin.resize(1);
    txParent.vin[0].scriptSig = CScript() << OP_11;
    txParent.vout.resize(1);
    txParent.vout[0].scriptPubKey = CScript() << OP_11 << OP_EQUAL;
    txParent.vout[0].nValue = 50 * COIN;
    AddToMempool(pool, entry.Fee(1000LL).FromTx(txParent));

    // Create child transaction spending parent's output
    CMutableTransaction txChild;
    txChild.vin.resize(1);
    txChild.vin[0].prevout.hash = txParent.GetHash();
    txChild.vin[0].prevout.n = 0;
    txChild.vin[0].scriptSig = CScript() << OP_11;
    txChild.vout.resize(1);
    txChild.vout[0].scriptPubKey = CScript() << OP_11 << OP_EQUAL;
    txChild.vout[0].nValue = 40 * COIN;
    AddToMempool(pool, entry.Fee(2000LL).FromTx(txChild));

    // Verify both transactions are in the mempool
    BOOST_CHECK_EQUAL(pool.size(), 2U);
    BOOST_CHECK(pool.exists(txParent.GetHash()));
    BOOST_CHECK(pool.exists(txChild.GetHash()));

    // Clear the mempool
    pool.TrimToSize(0);

    // Verify both parent and child are removed
    BOOST_CHECK_EQUAL(pool.size(), 0U);
    BOOST_CHECK(!pool.exists(txParent.GetHash()));
    BOOST_CHECK(!pool.exists(txChild.GetHash()));
}

BOOST_AUTO_TEST_SUITE_END()
