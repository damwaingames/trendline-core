#include <Python.h>

#include "trendline_core.h"

static PyObject *formula_tdee(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {"weight_kg", "height_cm", "age",
                            "activity",  "formula",   NULL};
    double weight_kg, height_cm, age, activity, tdee;
    int formula;
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "$ddddi:tl_formula_tdee", names,
                                     &weight_kg, &height_cm, &age, &activity,
                                     &formula)) {
        return NULL;
    }
    int found = tl_formula_tdee(weight_kg, height_cm, age, activity, formula, &tdee);
    if (found == TL_REFUSED) {
        PyErr_SetString(PyExc_ValueError,
                        "tl_formula_tdee can't use one of these numbers");
        return NULL;
    }
    if (found == TL_NOT_ENOUGH) {
        Py_RETURN_NONE;
    }
    return PyFloat_FromDouble(tdee);
}

static PyMethodDef methods[] = {
    {"tl_formula_tdee", (PyCFunction)(void (*)(void))formula_tdee,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {NULL, NULL, 0, NULL},
};

static int add_constants(PyObject *module) {
    if (PyModule_AddIntMacro(module, TL_FORMULA_NOT_CHOSEN) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_HIGHER) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_MIDWAY) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_LOWER) < 0) {
        return -1;
    }
    return 0;
}

PyABIInfo_VAR(abi_info);

static PyModuleDef_Slot slots[] = {
    {Py_mod_abi, &abi_info},
    {Py_mod_exec, add_constants},
    {0, NULL},
};

static struct PyModuleDef definition = {
    PyModuleDef_HEAD_INIT,
    .m_name = "_core",
    .m_methods = methods,
    .m_slots = slots,
};

/* Python 3.15's newer PyModExport hook is still unknown to abi3audit and to setuptools
   on Windows. */
PyMODINIT_FUNC PyInit__core(void) { return PyModuleDef_Init(&definition); }
