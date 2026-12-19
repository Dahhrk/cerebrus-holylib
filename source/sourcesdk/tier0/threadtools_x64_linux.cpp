// x64 linux dedicated servers inline the small threadtools functions instead of
// exporting them, so unlike the 32-bit builds they cannot be resolved from the
// engine at runtime. Provide the canonical implementations here.
// Only compiled into the linux x64 build (see premake5.lua).

#include "tier0/platform.h"
#include "tier0/threadtools.h"

#if defined(POSIX) && defined(PLATFORM_64BITS)

static inline bool ThreadTools_CAS64(volatile int64* p, int64 comperand, int64 newValue)
{
	return __sync_bool_compare_and_swap(p, comperand, newValue);
}

static inline int64 ThreadTools_PackLockInfo(uint32 writerId, int nReaders)
{
	int64 val;
	uint32 parts[2];
	parts[0] = writerId;
	memcpy(&parts[1], &nReaders, sizeof(int));
	memcpy(&val, parts, sizeof(val));
	return val;
}

void CThreadSpinRWLock::SpinLockForWrite( const uint32 threadId )
{
	int i;

	for ( i = 1000; i != 0; --i )
	{
		if ( TryLockForWrite( threadId ) )
		{
			return;
		}
		ThreadPause();
	}

	for ( i = 20000; i != 0; --i )
	{
		if ( TryLockForWrite( threadId ) )
		{
			return;
		}

		ThreadPause();
		ThreadSleep( 0 );
	}

	for ( ;; ) // coded as for instead of while to make easy to breakpoint success
	{
		if ( TryLockForWrite( threadId ) )
		{
			return;
		}

		ThreadPause();
		ThreadSleep( 1 );
	}
}

void CThreadSpinRWLock::LockForRead()
{
	int i;

	// In order to grab a read lock, the number of readers must not change and no thread can own the write lock
	LockInfo_t oldValue;
	LockInfo_t newValue;

	oldValue.m_nReaders = m_lockInfo.m_nReaders;
	oldValue.m_writerId = 0;
	newValue.m_nReaders = oldValue.m_nReaders + 1;
	newValue.m_writerId = 0;

	int64 comperand = ThreadTools_PackLockInfo( oldValue.m_writerId, oldValue.m_nReaders );
	int64 exchange = ThreadTools_PackLockInfo( newValue.m_writerId, newValue.m_nReaders );

	if( m_nWriters == 0 && ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
		return;
	ThreadPause();
	oldValue.m_nReaders = m_lockInfo.m_nReaders;
	newValue.m_nReaders = oldValue.m_nReaders + 1;

	comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
	exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );

	for ( i = 1000; i != 0; --i )
	{
		if( m_nWriters == 0 && ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders + 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}

	for ( i = 20000; i != 0; --i )
	{
		if( m_nWriters == 0 && ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		ThreadSleep( 0 );
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders + 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}

	for ( ;; )
	{
		if( m_nWriters == 0 && ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		ThreadSleep( 1 );
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders + 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}
}

void CThreadSpinRWLock::UnlockRead()
{
	int i;

	Assert( m_lockInfo.m_nReaders > 0 && m_lockInfo.m_writerId == 0 );
	LockInfo_t oldValue;
	LockInfo_t newValue;

	oldValue.m_nReaders = m_lockInfo.m_nReaders;
	oldValue.m_writerId = 0;
	newValue.m_nReaders = oldValue.m_nReaders - 1;
	newValue.m_writerId = 0;

	int64 comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
	int64 exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );

	if( ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
		return;
	ThreadPause();
	oldValue.m_nReaders = m_lockInfo.m_nReaders;
	newValue.m_nReaders = oldValue.m_nReaders - 1;

	comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
	exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );

	for ( i = 500; i != 0; --i )
	{
		if( ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders - 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}

	for ( i = 20000; i != 0; --i )
	{
		if( ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		ThreadSleep( 0 );
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders - 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}

	for ( ;; )
	{
		if( ThreadTools_CAS64( (volatile int64*)&m_lockInfo, comperand, exchange ) )
			return;
		ThreadPause();
		ThreadSleep( 1 );
		oldValue.m_nReaders = m_lockInfo.m_nReaders;
		newValue.m_nReaders = oldValue.m_nReaders - 1;

		comperand = ThreadTools_PackLockInfo( 0, oldValue.m_nReaders );
		exchange = ThreadTools_PackLockInfo( 0, newValue.m_nReaders );
	}
}

void CThreadSpinRWLock::UnlockWrite()
{
	Assert( m_lockInfo.m_writerId == ThreadGetCurrentId() && m_lockInfo.m_nReaders == 0 );
	int64 val = ThreadTools_PackLockInfo( 0, 0 );
	__sync_lock_test_and_set( (volatile int64*)&m_lockInfo, val );
	m_nWriters--;
}

void CThreadFastMutex::Lock( const ThreadId_t threadId, unsigned nSpinSleepTime ) volatile
{
	if ( TryLockInline( threadId ) )
	{
		return;
	}

#if defined( _DEBUG ) && defined( WIN32 )
	static_assert( true, "" );
#endif

	int i;
	if ( nSpinSleepTime )
	{
		for ( i = 1000; i != 0; --i )
		{
			if ( TryLockInline( threadId ) )
			{
				return;
			}
			ThreadPause();
		}

		for ( i = 20000; i != 0; --i )
		{
			if ( TryLockInline( threadId ) )
			{
				return;
			}

			ThreadPause();
			ThreadSleep( 0 );
		}

		for ( ;; )
		{
			if ( TryLockInline( threadId ) )
			{
				return;
			}

			ThreadPause();
			ThreadSleep( nSpinSleepTime );
		}
	}
	else
	{
		for ( ;; )
		{
			if ( TryLockInline( threadId ) )
			{
				return;
			}

			ThreadPause();
		}
	}
}

#endif
