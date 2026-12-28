#pragma once
#include "../Python.h"
namespace boost { namespace python {
struct object { object() {} template<class T> object(const T&) {} PyObject* ptr() const { return 0; } };
struct tuple : object { tuple() {} tuple& operator+=(const object&) { return *this; } };
struct list : object { list() {} template<class T> void append(const T&) {} };
struct str : object { str() {} template<class T> str(const T&) {} };
template<class... A> tuple make_tuple(const A&...) { return tuple(); }
template<class T> struct extract { extract(const object&) {} operator T() const { return T(); } T operator()() const { return T(); } bool check() const { return false; } };
inline int len(const object&) { return 0; }
} }
