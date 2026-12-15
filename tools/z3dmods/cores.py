"""Setup work spread over the machine's cores. A set's rooms and scenes are made independently of
each other (each seeded by its own path), so the install hands them to a pool of worker processes
and takes the results back in order: the set is the same, made in a fraction of the time.

A worker that asks for more work does it itself; only the installing process holds the pool.
"""

from __future__ import annotations

import multiprocessing
import os
from collections.abc import Callable, Iterable
from concurrent.futures import Future, ProcessPoolExecutor
from functools import partial
from typing import Any

_pool: ProcessPoolExecutor | None = None


def _workers() -> int:
    """The cores this process may run on (os.process_cpu_count from Python 3.13 on; the package
    carries 3.12)."""
    if hasattr(os, "sched_getaffinity"):
        return len(os.sched_getaffinity(0)) or 1
    return os.cpu_count() or 1


def _executor() -> ProcessPoolExecutor | None:
    """The pool, None inside a worker or on a single core."""
    global _pool
    if multiprocessing.parent_process() is not None or _workers() < 2:
        return None
    if _pool is None:
        # A forked worker would carry the installing process's unwritten output and print it again.
        method = "forkserver" if "forkserver" in multiprocessing.get_all_start_methods() else "spawn"
        _pool = ProcessPoolExecutor(max_workers=_workers(), mp_context=multiprocessing.get_context(method))
    return _pool


def each(work: Callable[..., Any], items: Iterable[Any], *shared: Any) -> list[Any]:
    """[work(item, *shared) for item in items], the items spread over the cores. `work` is a
    module-level function; it and its arguments are pickled."""
    items = list(items)
    pool = _executor()
    if pool is None or len(items) < 2:
        return [work(item, *shared) for item in items]
    chunk = max(1, len(items) // (_workers() * 4))
    return list(pool.map(partial(_call, work, shared), items, chunksize=chunk))


def _call(work: Callable[..., Any], shared: tuple, item: Any) -> Any:
    return work(item, *shared)


def each_later(work: Callable[..., Any], items: Iterable[Any], *shared: Any
               ) -> Callable[[], list[Any]]:
    """each() begun now, each item on a core as one frees, in the items' order: the returned call
    waits for and gives the results. Work begun this way runs beside what the install does next."""
    items = list(items)
    pool = _executor()
    if pool is None:
        results = [work(item, *shared) for item in items]
        return lambda: results
    futures = [pool.submit(work, item, *shared) for item in items]
    return lambda: [future.result() for future in futures]


def later(work: Callable[..., Any], *args: Any) -> Future:
    """work(*args) begun on a core of its own; its result() is what it returned."""
    pool = _executor()
    if pool is None:
        done: Future = Future()
        done.set_result(work(*args))
        return done
    return pool.submit(work, *args)
