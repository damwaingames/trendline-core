#include <Python.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "trendline_core.h"

/* Doubles or ints, copied from Python. */
struct list {
    void *at;
    size_t count;
};

/* For PyArg_Parse, which calls it again with nothing given to free the copy if a later
   argument is wrong. */
static int read_list(PyObject *given, struct list *list, size_t size,
                     void (*copy)(PyObject *number, void *to)) {
    if (!given) {
        PyMem_Free(list->at);
        return 0;
    }
    PyObject *numbers = PySequence_Tuple(given);
    if (!numbers) {
        return 0;
    }
    list->count = (size_t)PyTuple_Size(numbers);
    list->at = PyMem_Calloc(list->count, size);
    if (!list->at) {
        PyErr_NoMemory();
    }
    for (size_t i = 0; i < list->count && !PyErr_Occurred(); i++) {
        copy(PyTuple_GetItem(numbers, (Py_ssize_t)i), (char *)list->at + i * size);
    }
    Py_DECREF(numbers);
    if (PyErr_Occurred()) {
        PyMem_Free(list->at);
        return 0;
    }
    return Py_CLEANUP_SUPPORTED;
}

static void copy_double(PyObject *number, void *to) {
    *(double *)to = PyFloat_AsDouble(number);
}

static void copy_int(PyObject *number, void *to) {
    *(int *)to = PyLong_AsInt(number);
    if (PyErr_Occurred() && PyErr_ExceptionMatches(PyExc_OverflowError)) {
        PyErr_SetString(PyExc_ValueError, "a whole number is too big");
    }
}

static int read_int(PyObject *given, void *into) {
    copy_int(given, into);
    return !PyErr_Occurred();
}

static int read_doubles(PyObject *given, void *into) {
    return read_list(given, into, sizeof(double), copy_double);
}

static int read_ints(PyObject *given, void *into) {
    return read_list(given, into, sizeof(int), copy_int);
}

/* A number for each day of a week. */
static int read_week(PyObject *given, void *into, size_t size,
                     int (*read)(PyObject *given, void *into)) {
    struct list list;
    if (!read(given, &list)) {
        return 0;
    }
    bool whole_week = list.count == 7;
    if (whole_week) {
        memcpy(into, list.at, 7 * size);
    } else {
        PyErr_SetString(PyExc_ValueError, "a week needs 7 numbers");
    }
    PyMem_Free(list.at);
    return whole_week;
}

static int read_week_of_doubles(PyObject *given, void *into) {
    return read_week(given, into, sizeof(double), read_doubles);
}

static int read_week_of_ints(PyObject *given, void *into) {
    return read_week(given, into, sizeof(int), read_ints);
}

static PyObject *refuse(const char *function) {
    return PyErr_Format(PyExc_ValueError, "%s can't use one of these numbers",
                        function);
}

static PyObject *formula_tdee(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {"weight_kg", "height_cm", "age",
                            "activity",  "formula",   NULL};
    double weight_kg, height_cm, age, activity, tdee;
    int formula;
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "$ddddO&:tl_formula_tdee", names,
                                     &weight_kg, &height_cm, &age, &activity, read_int,
                                     &formula)) {
        return NULL;
    }
    int found = tl_formula_tdee(weight_kg, height_cm, age, activity, formula, &tdee);
    if (found == TL_REFUSED) {
        return refuse("tl_formula_tdee");
    }
    if (found == TL_NOT_ENOUGH) {
        Py_RETURN_NONE;
    }
    return PyFloat_FromDouble(tdee);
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
    struct list weight_kg, kcal;
    double guess;
    struct tl_settings settings = tl_usual_settings;
    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "O&O&d|$ddddddddddd:tl_follow", names, read_doubles,
            &weight_kg, read_doubles, &kcal, &guess, &settings.water_fade,
            &settings.water_sd, &settings.unguessed_water_sd, &settings.noise_sd,
            &settings.drift_sd, &settings.first_climb_sd, &settings.climb_fade,
            &settings.climb_sd, &settings.food_water, &settings.food_water_sd,
            &settings.unlogged_sd)) {
        return NULL;
    }

    PyObject *answer = NULL;
    size_t offset, count;
    struct tl_day *found = PyMem_Calloc(weight_kg.count, sizeof *found);
    if (!found) {
        PyErr_NoMemory();
        goto done;
    }
    if (weight_kg.count != kcal.count) {
        PyErr_SetString(PyExc_ValueError,
                        "tl_follow needs weight_kg and kcal for the same days");
        goto done;
    }
    if (tl_follow(weight_kg.at, kcal.at, kcal.count, guess, &settings, &offset, &count,
                  found) == TL_REFUSED) {
        refuse("tl_follow");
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
    PyMem_Free(kcal.at);
    PyMem_Free(weight_kg.at);
    return answer;
}

/* A list of whole numbers. */
static PyObject *whole_list(const int *numbers, size_t count) {
    PyObject *list = PyList_New((Py_ssize_t)count);
    for (size_t i = 0; list && i < count; i++) {
        PyObject *value = PyLong_FromLong(numbers[i]);
        if (!value) {
            Py_CLEAR(list);
            break;
        }
        PyList_SetItem(list, (Py_ssize_t)i, value);
    }
    return list;
}

static PyObject *split(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {"kcal", "extra", NULL};
    int kcal, days[7];
    double extra[7];
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "$O&O&:tl_split", names, read_int,
                                     &kcal, read_week_of_doubles, extra)) {
        return NULL;
    }
    if (tl_split(kcal, extra, days) == TL_REFUSED) {
        return refuse("tl_split");
    }
    return whole_list(days, 7);
}

static PyObject *week_due(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {"today",         "has_tdee", "phase", "rate",
                            "calorie_floor", "extra",    "saved", NULL};
    static char *saved_names[] = {"start", "since", "kcal",  "days",
                                  "phase", "rate",  "floor", NULL};
    int today, has_tdee, phase, due, start;
    double rate, calorie_floor, extra[7];
    PyObject *given;
    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "$O&pO&ddO&O:tl_week_due", names,
                                     read_int, &today, &has_tdee, read_int, &phase,
                                     &rate, &calorie_floor, read_week_of_doubles, extra,
                                     &given)) {
        return NULL;
    }
    struct tl_saved_week saved;
    if (given != Py_None && !PyDict_Check(given)) {
        PyErr_SetString(PyExc_TypeError, "saved has to be a dict or None");
        return NULL;
    }
    if (given != Py_None) {
        PyObject *nothing = PyTuple_New(0);
        int parsed =
            nothing && PyArg_ParseTupleAndKeywords(
                           nothing, given, "$O&O&O&O&O&dd:tl_week_due", saved_names,
                           read_int, &saved.start, read_int, &saved.since, read_int,
                           &saved.kcal, read_week_of_ints, saved.days, read_int,
                           &saved.phase, &saved.rate, &saved.floor);
        Py_XDECREF(nothing);
        if (!parsed) {
            return NULL;
        }
    }
    if (tl_week_due(today, has_tdee, phase, rate, calorie_floor, extra,
                    given == Py_None ? NULL : &saved, &due, &start) == TL_REFUSED) {
        return refuse("tl_week_due");
    }
    return due ? PyLong_FromLong(start) : Py_NewRef(Py_None);
}

static PyObject *weeks_cutting(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {
        "first_weigh_in", "break_first", "break_last", "given_start",
        "given_phase",    "today",       NULL};
    int first_weigh_in, today, weeks;
    struct list break_first, break_last, given_start, given_phase;
    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "$O&O&O&O&O&O&:tl_weeks_cutting", names, read_int,
            &first_weigh_in, read_ints, &break_first, read_ints, &break_last, read_ints,
            &given_start, read_ints, &given_phase, read_int, &today)) {
        return NULL;
    }
    int found = TL_REFUSED;
    if (break_first.count == break_last.count &&
        given_start.count == given_phase.count) {
        found = tl_weeks_cutting(first_weigh_in, break_first.at, break_last.at,
                                 break_first.count, given_start.at, given_phase.at,
                                 given_start.count, today, &weeks);
    }
    PyMem_Free(given_phase.at);
    PyMem_Free(given_start.at);
    PyMem_Free(break_last.at);
    PyMem_Free(break_first.at);
    return found == TL_REFUSED ? refuse("tl_weeks_cutting") : PyLong_FromLong(weeks);
}

static PyObject *eats_more_unlogged(PyObject *module, PyObject *args,
                                    PyObject *kwargs) {
    (void)module;
    static char *names[] = {"first_day",   "unlogged_kcal", "kcal",  "given_start",
                            "given_since", "start",         "since", NULL};
    int first_day, start, since, mention;
    struct list unlogged_kcal, kcal, given_start, given_since;
    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "$O&O&O&O&O&O&O&:tl_eats_more_unlogged", names, read_int,
            &first_day, read_doubles, &unlogged_kcal, read_doubles, &kcal, read_ints,
            &given_start, read_ints, &given_since, read_int, &start, read_int,
            &since)) {
        return NULL;
    }
    int found = TL_REFUSED;
    if (unlogged_kcal.count == kcal.count && given_start.count == given_since.count) {
        found = tl_eats_more_unlogged(first_day, unlogged_kcal.at, kcal.at, kcal.count,
                                      given_start.at, given_since.at, given_start.count,
                                      start, since, &mention);
    }
    PyMem_Free(given_since.at);
    PyMem_Free(given_start.at);
    PyMem_Free(kcal.at);
    PyMem_Free(unlogged_kcal.at);
    return found == TL_REFUSED ? refuse("tl_eats_more_unlogged")
                               : PyBool_FromLong(mention);
}

static PyObject *plan_week(PyObject *module, PyObject *args, PyObject *kwargs) {
    (void)module;
    static char *names[] = {
        "first_day",  "trend_kg",      "food_water_kg", "kcal",
        "tdee",       "today",         "start",         "phase",
        "rate",       "calorie_floor", "extra",         "given_start",
        "given_kcal", "given_phase",   "replaces",      NULL};
    int first_day, today, start, phase;
    double tdee, rate, calorie_floor, extra[7];
    struct list trend_kg, food_water_kg, kcal;
    struct list given_start, given_kcal, given_phase, replaces;
    if (!PyArg_ParseTupleAndKeywords(
            args, kwargs, "$O&O&O&O&dO&O&O&ddO&O&O&O&O&:tl_plan_week", names, read_int,
            &first_day, read_doubles, &trend_kg, read_doubles, &food_water_kg,
            read_doubles, &kcal, &tdee, read_int, &today, read_int, &start, read_int,
            &phase, &rate, &calorie_floor, read_week_of_doubles, extra, read_ints,
            &given_start, read_ints, &given_kcal, read_ints, &given_phase, read_ints,
            &replaces)) {
        return NULL;
    }
    int found = TL_REFUSED;
    struct tl_plan plan;
    if (trend_kg.count == kcal.count && food_water_kg.count == kcal.count &&
        given_start.count == given_phase.count &&
        given_kcal.count == given_phase.count) {
        found = tl_plan_week(first_day, trend_kg.at, food_water_kg.at, kcal.at,
                             kcal.count, tdee, today, start, phase, rate, calorie_floor,
                             extra, given_start.at, given_kcal.at, given_phase.at,
                             given_start.count, replaces.at, replaces.count, &plan);
    }
    PyMem_Free(replaces.at);
    PyMem_Free(given_phase.at);
    PyMem_Free(given_kcal.at);
    PyMem_Free(given_start.at);
    PyMem_Free(kcal.at);
    PyMem_Free(food_water_kg.at);
    PyMem_Free(trend_kg.at);
    return found == TL_REFUSED
               ? refuse("tl_plan_week")
               : Py_BuildValue("{s:i,s:i,s:i,s:N}", "target", plan.target, "limit",
                               plan.limit, "without", plan.without, "days",
                               whole_list(plan.days, 7));
}

static PyMethodDef methods[] = {
    {"tl_formula_tdee", (PyCFunction)(void (*)(void))formula_tdee,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {"tl_follow", (PyCFunction)(void (*)(void))follow, METH_VARARGS | METH_KEYWORDS,
     NULL},
    {"tl_eats_more_unlogged", (PyCFunction)(void (*)(void))eats_more_unlogged,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {"tl_plan_week", (PyCFunction)(void (*)(void))plan_week,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {"tl_split", (PyCFunction)(void (*)(void))split, METH_VARARGS | METH_KEYWORDS,
     NULL},
    {"tl_week_due", (PyCFunction)(void (*)(void))week_due, METH_VARARGS | METH_KEYWORDS,
     NULL},
    {"tl_weeks_cutting", (PyCFunction)(void (*)(void))weeks_cutting,
     METH_VARARGS | METH_KEYWORDS, NULL},
    {NULL, NULL, 0, NULL},
};

#define CONSTANT(name) {#name, name}

static const struct {
    const char *name;
    int value;
} constants[] = {
    CONSTANT(TL_FORMULA_NOT_CHOSEN), CONSTANT(TL_FORMULA_HIGHER),
    CONSTANT(TL_FORMULA_MIDWAY),     CONSTANT(TL_FORMULA_LOWER),
    CONSTANT(TL_PHASE_NOT_CHOSEN),   CONSTANT(TL_PHASE_CUTTING),
    CONSTANT(TL_PHASE_MAINTENANCE),  CONSTANT(TL_PHASE_BULKING),
    CONSTANT(TL_LIMIT_NONE),         CONSTANT(TL_LIMIT_CAP),
    CONSTANT(TL_LIMIT_RESULTS),      CONSTANT(TL_LIMIT_TOO_FAST),
    CONSTANT(TL_LIMIT_FLOOR),        CONSTANT(TL_ASK_SD),
    CONSTANT(TL_ASK_KCAL),
};

static int add_constants(PyObject *module) {
    for (size_t i = 0; i < sizeof constants / sizeof *constants; i++) {
        if (PyModule_AddIntConstant(module, constants[i].name, constants[i].value) <
            0) {
            return -1;
        }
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
