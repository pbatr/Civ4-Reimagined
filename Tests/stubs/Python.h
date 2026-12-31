#pragma once
#include <stdint.h>
// The tests never run Python code: these stand-ins only have to compile and return "nothing".
struct PyObject;
inline PyObject* const Py_None = 0;
#define Py_INCREF(x) ((void)0)
#define Py_DECREF(x) ((void)0)
inline bool PyInt_Check(PyObject*) { return true; }
inline PyObject* PyInt_FromLong(long value) { return (PyObject*)(intptr_t)value; } // the number itself
inline PyObject* PyFloat_FromDouble(double) { return 0; }
inline PyObject* PyString_FromString(const char*) { return 0; }
inline PyObject* PyString_FromStringAndSize(const char*, int) { return 0; }
inline PyObject* PyUnicode_FromWideChar(const wchar_t*, int) { return 0; }
inline PyObject* PyList_New(int) { return 0; }
inline int PyList_SetItem(PyObject*, int, PyObject*) { return 0; }
inline int PySequence_Length(PyObject*) { return 0; }
inline PyObject* PySequence_GetItem(PyObject*, int) { return 0; }
inline long PyInt_AsLong(PyObject*) { return 0; }
