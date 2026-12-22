// Copyright (c) 2024 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <policy/policy.h>
#include <test/util/txmempool.h>
#include <txmempool.h>

#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(removemempoolentry_tests, TestingSetup)

BOOST_AUTO_TEST_CASE(removemempoolentry_basic)
{
    // Test that removeRecursive removes a single transaction from the mempool
    // This is the underlying mechanism used by the removemempoolentry RPC

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);
    TestMemPoolEntryHelper entry;

    // Create and add a transaction to the mempool
    CMutableTransaction tx1;
    tx1.vin.resize(1);
    tx1.vin[0].scriptSig = CScript() << OP_1;
    tx1.vout.resize(1);
    tx1.vout[0].scriptPubKey = CScript() << OP_1 << OP_EQUAL;
    tx1.vout[0].nValue = 10 * COIN;
    AddToMempool(pool, entry.Fee(1000LL).FromTx(tx1));

    // Verify transaction is in the mempool
    BOOST_CHECK_EQUAL(pool.size(), 1U);
    BOOST_CHECK(pool.exists(tx1.GetHash()));

    // Remove the transaction using removeRecursive - same as removemempoolentry RPC
    pool.removeRecursive(CTransaction(tx1), MemPoolRemovalReason::BLOCK);

    // Verify mempool is empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);
    BOOST_CHECK(!pool.exists(tx1.GetHash()));
}

BOOST_AUTO_TEST_CASE(removemempoolentry_not_found)
{
    // Test that removing a non-existent transaction doesn't cause issues

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);

    // Create a transaction but don't add it to the mempool
    CMutableTransaction tx1;
    tx1.vin.resize(1);
    tx1.vin[0].scriptSig = CScript() << OP_1;
    tx1.vout.resize(1);
    tx1.vout[0].scriptPubKey = CScript() << OP_1 << OP_EQUAL;
    tx1.vout[0].nValue = 10 * COIN;

    // Verify mempool is empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);
    BOOST_CHECK(!pool.exists(tx1.GetHash()));

    // Try to remove the non-existent transaction - should not cause any issues
    pool.removeRecursive(CTransaction(tx1), MemPoolRemovalReason::BLOCK);

    // Verify mempool is still empty
    BOOST_CHECK_EQUAL(pool.size(), 0U);
}

BOOST_AUTO_TEST_CASE(removemempoolentry_with_descendants)
{
    // Test removing a transaction with descendants removes all of them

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

    // Remove the parent transaction - should also remove the child
    pool.removeRecursive(CTransaction(txParent), MemPoolRemovalReason::BLOCK);

    // Verify both parent and child are removed
    BOOST_CHECK_EQUAL(pool.size(), 0U);
    BOOST_CHECK(!pool.exists(txParent.GetHash()));
    BOOST_CHECK(!pool.exists(txChild.GetHash()));
}

BOOST_AUTO_TEST_CASE(removemempoolentry_child_only)
{
    // Test removing only a child transaction leaves the parent intact

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);
    TestMemPoolEntryHelper entry;

    // Create parent transaction
    CMutableTransaction txParent;
    txParent.vin.resize(1);
    txParent.vin[0].scriptSig = CScript() << OP_12;
    txParent.vout.resize(1);
    txParent.vout[0].scriptPubKey = CScript() << OP_12 << OP_EQUAL;
    txParent.vout[0].nValue = 50 * COIN;
    AddToMempool(pool, entry.Fee(1000LL).FromTx(txParent));

    // Create child transaction spending parent's output
    CMutableTransaction txChild;
    txChild.vin.resize(1);
    txChild.vin[0].prevout.hash = txParent.GetHash();
    txChild.vin[0].prevout.n = 0;
    txChild.vin[0].scriptSig = CScript() << OP_12;
    txChild.vout.resize(1);
    txChild.vout[0].scriptPubKey = CScript() << OP_12 << OP_EQUAL;
    txChild.vout[0].nValue = 40 * COIN;
    AddToMempool(pool, entry.Fee(2000LL).FromTx(txChild));

    // Verify both transactions are in the mempool
    BOOST_CHECK_EQUAL(pool.size(), 2U);
    BOOST_CHECK(pool.exists(txParent.GetHash()));
    BOOST_CHECK(pool.exists(txChild.GetHash()));

    // Remove only the child transaction
    pool.removeRecursive(CTransaction(txChild), MemPoolRemovalReason::BLOCK);

    // Verify only child is removed, parent remains
    BOOST_CHECK_EQUAL(pool.size(), 1U);
    BOOST_CHECK(pool.exists(txParent.GetHash()));
    BOOST_CHECK(!pool.exists(txChild.GetHash()));
}

BOOST_AUTO_TEST_CASE(removemempoolentry_chain_of_three)
{
    // Test removing a transaction in a chain of three removes it and all descendants

    CTxMemPool& pool = *Assert(m_node.mempool);
    LOCK2(cs_main, pool.cs);
    TestMemPoolEntryHelper entry;

    // Create grandparent transaction
    CMutableTransaction txGrandparent;
    txGrandparent.vin.resize(1);
    txGrandparent.vin[0].scriptSig = CScript() << OP_13;
    txGrandparent.vout.resize(1);
    txGrandparent.vout[0].scriptPubKey = CScript() << OP_13 << OP_EQUAL;
    txGrandparent.vout[0].nValue = 50 * COIN;
    AddToMempool(pool, entry.Fee(1000LL).FromTx(txGrandparent));

    // Create parent transaction spending grandparent's output
    CMutableTransaction txParent;
    txParent.vin.resize(1);
    txParent.vin[0].prevout.hash = txGrandparent.GetHash();
    txParent.vin[0].prevout.n = 0;
    txParent.vin[0].scriptSig = CScript() << OP_13;
    txParent.vout.resize(1);
    txParent.vout[0].scriptPubKey = CScript() << OP_13 << OP_EQUAL;
    txParent.vout[0].nValue = 40 * COIN;
    AddToMempool(pool, entry.Fee(2000LL).FromTx(txParent));

    // Create child transaction spending parent's output
    CMutableTransaction txChild;
    txChild.vin.resize(1);
    txChild.vin[0].prevout.hash = txParent.GetHash();
    txChild.vin[0].prevout.n = 0;
    txChild.vin[0].scriptSig = CScript() << OP_13;
    txChild.vout.resize(1);
    txChild.vout[0].scriptPubKey = CScript() << OP_13 << OP_EQUAL;
    txChild.vout[0].nValue = 30 * COIN;
    AddToMempool(pool, entry.Fee(3000LL).FromTx(txChild));

    // Verify all three transactions are in the mempool
    BOOST_CHECK_EQUAL(pool.size(), 3U);
    BOOST_CHECK(pool.exists(txGrandparent.GetHash()));
    BOOST_CHECK(pool.exists(txParent.GetHash()));
    BOOST_CHECK(pool.exists(txChild.GetHash()));

    // Remove the parent transaction - should also remove the child but not grandparent
    pool.removeRecursive(CTransaction(txParent), MemPoolRemovalReason::BLOCK);

    // Verify parent and child are removed, grandparent remains
    BOOST_CHECK_EQUAL(pool.size(), 1U);
    BOOST_CHECK(pool.exists(txGrandparent.GetHash()));
    BOOST_CHECK(!pool.exists(txParent.GetHash()));
    BOOST_CHECK(!pool.exists(txChild.GetHash()));
}

BOOST_AUTO_TEST_SUITE_END()
