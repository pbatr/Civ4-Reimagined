#pragma once
#include "../Python.h"
namespace boost { namespace python {
struct object
{
	object() : pointer(0) {}
	template<class T> object(const T&) : pointer(0) {}
	template<class T> object(T* wrapped) : pointer((PyObject*)wrapped) {}
	PyObject* ptr() const { return pointer; }
	PyObject* pointer; // whatever was passed to Python
};
struct tuple : object { tuple() {} tuple& operator+=(const object&) { return *this; } };
struct list : object { list() {} template<class T> void append(const T&) {} };
struct str : object { str() {} template<class T> str(const T&) {} };
template<class... A> tuple make_tuple(const A&...) { return tuple(); }
template<class T> struct extract { extract(const object&) {} operator T() const { return T(); } T operator()() const { return T(); } bool check() const { return false; } };
inline int len(const object&) { return 0; }
} }
