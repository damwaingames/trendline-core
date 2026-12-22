#include <Python.h>
#include <stdbool.h>
#include <stddef.h>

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

static bool read_numbers(PyObject *numbers, double *into) {
    for (Py_ssize_t i = 0; i < PyTuple_Size(numbers); i++) {
        into[i] = PyFloat_AsDouble(PyTuple_GetItem(numbers, i));
        if (into[i] == -1 && PyErr_Occurred()) {
            return false;
        }
    }
    return true;
}

/* A list of one field from each day. */
static PyObject *column(const struct tl_day *found, size_t count, size_t field) {
    PyObject *list = PyList_New((Py_ssize_t)count);
    for (size_t i = 0; list && i < count; i++) {
        const char *at = (const char *)&found[i] + field;
        PyObject *value = field == offsetof(struct tl_day, set_aside)
                              ? PyBool_FromLong(*(const int *)at)
                              : PyFloat_FromDouble(*(const double *)at);
        if (!value) {
            Py_CLEAR(list);
            break;
        }
        PyList_SetItem(list, (Py_ssize_t)i, value);
    }
    return list;
}

static PyObject *follow(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {"weight_kg",     "kcal",        "guess",
                            "water_fade",    "water_sd",    "unguessed_water_sd",
                            "noise_sd",      "drift_sd",    "first_climb_sd",
                            "climb_fade",    "climb_sd",    "food_water",
                            "food_water_sd", "unlogged_sd", NULL};
    PyObject *weights_given, *kcal_given;
    double guess;
    struct tl_settings settings = tl_usual_settings;
    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "OOd|$ddddddddddd:tl_follow", names, &weights_given,
            &kcal_given, &guess, &settings.water_fade, &settings.water_sd,
            &settings.unguessed_water_sd, &settings.noise_sd, &settings.drift_sd,
            &settings.first_climb_sd, &settings.climb_fade, &settings.climb_sd,
            &settings.food_water, &settings.food_water_sd, &settings.unlogged_sd)) {
        return NULL;
    }

    PyObject *answer = NULL;
    double *numbers = NULL;
    struct tl_day *found = NULL;
    PyObject *weights = PySequence_Tuple(weights_given);
    PyObject *kcals = weights ? PySequence_Tuple(kcal_given) : NULL;
    if (!kcals) {
        goto done;
    }
    if (PyTuple_Size(weights) != PyTuple_Size(kcals)) {
        PyErr_SetString(PyExc_ValueError,
                        "tl_follow needs weight_kg and kcal for the same days");
        goto done;
    }
    size_t days = (size_t)PyTuple_Size(weights);
    numbers = PyMem_Calloc(days, 2 * sizeof *numbers);
    found = PyMem_Calloc(days, sizeof *found);
    if (!numbers || !found) {
        PyErr_NoMemory();
        goto done;
    }
    if (!read_numbers(weights, numbers) || !read_numbers(kcals, numbers + days)) {
        goto done;
    }
    size_t offset, count;
    if (tl_follow(numbers, numbers + days, days, guess, &settings, &offset, &count,
                  found) == TL_REFUSED) {
        PyErr_SetString(PyExc_ValueError, "tl_follow can't use one of these numbers");
        goto done;
    }
    answer = Py_BuildValue(
        "{s:n,s:N,s:N,s:N,s:N,s:N,s:N,s:N,s:N}", "offset", (Py_ssize_t)offset,
        "trend_kg", column(found, count, offsetof(struct tl_day, trend_kg)), "tdee",
        column(found, count, offsetof(struct tl_day, tdee)), "tdee_sd",
        column(found, count, offsetof(struct tl_day, tdee_sd)), "set_aside",
        column(found, count, offsetof(struct tl_day, set_aside)), "food_water_kg",
        column(found, count, offsetof(struct tl_day, food_water_kg)), "unlogged_kcal",
        column(found, count, offsetof(struct tl_day, unlogged_kcal)), "miss_kg",
        column(found, count, offsetof(struct tl_day, miss_kg)), "miss_variance",
        column(found, count, offsetof(struct tl_day, miss_variance)));
done:
    PyMem_Free(found);
    PyMem_Free(numbers);
    Py_XDECREF(kcals);
    Py_XDECREF(weights);
    return answer;
}

static PyMethodDef methods[] = {
    {"tl_formula_tdee", (PyCFunction)(void (*)(void))formula_tdee,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {"tl_follow", (PyCFunction)(void (*)(void))follow, METH_VARARGS | METH_KEYWORDS,
     NULL},
    {NULL, NULL, 0, NULL},
};

static int add_constants(PyObject *module) {
    if (PyModule_AddIntMacro(module, TL_FORMULA_NOT_CHOSEN) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_HIGHER) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_MIDWAY) < 0 ||
        PyModule_AddIntMacro(module, TL_FORMULA_LOWER) < 0 ||
        PyModule_AddIntMacro(module, TL_ASK_SD) < 0 ||
        PyModule_AddIntMacro(module, TL_ASK_KCAL) < 0) {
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
