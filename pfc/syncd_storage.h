#pragma once
#include "synchro.h"

namespace pfc {
// Read/write lock guarded object store for safe concurrent access
template<typename t_object>
class syncd_storage {
private:
	typedef syncd_storage<t_object> t_self;
public:
	syncd_storage() {}
	template<typename t_source>
	syncd_storage(const t_source & p_source) : m_object(p_source) {}
	template<typename t_source>
	void set(t_source && p_in) {
		inWriteSync(m_sync);
		m_object = std::forward<t_source>( p_in );
	}
	template<typename t_destination>
	void get(t_destination & p_out) const {
		inReadSync(m_sync);
		p_out = m_object;
	}
	t_object get() const {
		inReadSync(m_sync);
		return m_object;
	}
	template<typename t_source>
	const t_self & operator=(t_source && p_source) {set(std::forward<t_source>(p_source)); return *this;}
private:
	mutable ::pfc::readWriteLock m_sync;
	t_object m_object;
};

// Object store for safe concurrent access
// With 'has changed since last read' flag
template<typename t_object>
class syncd_storage_flagged {
private:
	typedef syncd_storage_flagged<t_object> t_self;
public:
    syncd_storage_flagged() {}
	template<typename t_source>
	syncd_storage_flagged(const t_source & p_source, bool initChanged = false) : m_changed_flag(initChanged), m_object(p_source) {}
	void set_changed(bool p_flag = true) {
        PFC_INSYNC(m_sync);
		m_changed_flag = p_flag;
	}
	template<typename t_source>
	void set(t_source && p_in) {
        PFC_INSYNC(m_sync);
		m_object = std::forward<t_source>(p_in);
		m_changed_flag = true;
	}
	bool has_changed() const {
		// No point in locking here
		// PFC_INSYNC(m_sync);
		return m_changed_flag;
	}
	t_object peek() const {PFC_INSYNC(m_sync); return m_object;}
	template<typename t_destination>
	bool get_if_changed(t_destination & p_out) {
        PFC_INSYNC(m_sync);
		if (m_changed_flag) {
			p_out = m_object;
			m_changed_flag = false;
			return true;
		} else {
			return false;
		}
	}
	t_object get() {
        PFC_INSYNC(m_sync);
		m_changed_flag = false;
		return m_object;
	}
	t_object get( bool & bHasChanged ) {
        PFC_INSYNC(m_sync);
		bHasChanged = m_changed_flag;
		m_changed_flag = false;
		return m_object;
	}
	template<typename t_destination>
	void get(t_destination & p_out) {
        PFC_INSYNC(m_sync);
		p_out = m_object;
		m_changed_flag = false;
	}
	template<typename t_source>
	const t_self & operator=(t_source && p_source) {set(std::forward<t_source>(p_source)); return *this;}

	template<typename arg_t>
	bool compare_and_set(arg_t&& arg) {
		PFC_INSYNC(m_sync);
		bool ret = false;
		if (arg != m_object) {
			m_object = std::forward<arg_t>(arg);
			m_changed_flag = true;
			ret = true;
		}
		return ret;
	}
private:
	volatile bool m_changed_flag = false;
	mutable ::pfc::mutex m_sync; // no point in readWriteLock, this class is specifically meant for one reader that polls if changed
	t_object m_object;
};

}
