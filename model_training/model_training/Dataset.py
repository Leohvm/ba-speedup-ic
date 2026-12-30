import random

import numpy as np
import pyarrow.parquet as pq
import torch
from torch.utils.data import IterableDataset

DEFAULT_CHUNK_SIZE = 50_000
DEFAULT_SEED = 42


def get_parquet_row_count(parquet_files: list[str]) -> int:
    """Return the total number of rows in a list of Parquet shards."""
    return sum(pq.ParquetFile(path).metadata.num_rows for path in parquet_files)


class ParquetIterableDataset(IterableDataset):
    """Stream Parquet shards, optionally changing their order each epoch."""

    def __init__(
        self,
        parquet_files: list[str],
        row_count: int,
        shuffle_shards: bool = False,
        chunk_size: int = DEFAULT_CHUNK_SIZE,
        seed: int = DEFAULT_SEED,
    ) -> None:
        super().__init__()
        self.parquet_files = parquet_files
        self.row_count = row_count
        self.shuffle_shards = shuffle_shards
        self.chunk_size = chunk_size
        self.seed = seed
        self._epoch = 0

    def __len__(self) -> int:
        return self.row_count

    def _ordered_files(self) -> list[str]:
        files = list(self.parquet_files)
        if self.shuffle_shards:
            random.Random(self.seed + self._epoch).shuffle(files)
        self._epoch += 1
        return files

    def _iter_batches(self, columns: list[str]):
        for path in self._ordered_files():
            parquet_file = pq.ParquetFile(path)
            yield from (
                batch.to_pandas()
                for batch in parquet_file.iter_batches(
                    batch_size=self.chunk_size,
                    columns=columns,
                )
            )


class QpBlockIterableDataset(ParquetIterableDataset):
    """Stream matrix-training rows as cost and block tensors."""

    def __init__(
        self,
        parquet_files: list[str],
        row_count: int,
        block_columns: list[str],
        shuffle_shards: bool = False,
        chunk_size: int = DEFAULT_CHUNK_SIZE,
        seed: int = DEFAULT_SEED,
    ) -> None:
        super().__init__(parquet_files, row_count, shuffle_shards, chunk_size, seed)
        self.block_columns = block_columns

    def __iter__(self):
        columns = ["costs", *self.block_columns]
        for batch in self._iter_batches(columns):
            costs = batch["costs"].to_numpy(dtype=np.float32, copy=False)
            blocks = batch[self.block_columns].to_numpy(
                dtype=np.float32,
                copy=False,
            )
            for index in range(len(batch)):
                yield (
                    torch.tensor(costs[index], dtype=torch.float32),
                    torch.from_numpy(blocks[index].copy()),
                )


class QpLambdaIterableDataset(ParquetIterableDataset):
    """Stream lambda-training rows as cost, distortion, and rate tensors."""

    def __init__(
        self,
        parquet_files: list[str],
        row_count: int,
        cost_columns: list[str],
        distortion_columns: list[str],
        rate_columns: list[str],
        shuffle_shards: bool = False,
        chunk_size: int = DEFAULT_CHUNK_SIZE,
        seed: int = DEFAULT_SEED,
    ) -> None:
        super().__init__(parquet_files, row_count, shuffle_shards, chunk_size, seed)
        self.cost_columns = cost_columns
        self.distortion_columns = distortion_columns
        self.rate_columns = rate_columns

    def __iter__(self):
        columns = [
            *self.cost_columns,
            *self.distortion_columns,
            *self.rate_columns,
        ]
        for batch in self._iter_batches(columns):
            costs = batch[self.cost_columns].to_numpy(
                dtype=np.float32,
                copy=False,
            )
            c_dist = batch[self.distortion_columns].to_numpy(
                dtype=np.float32,
                copy=False,
            )
            c_rate = batch[self.rate_columns].to_numpy(
                dtype=np.float32,
                copy=False,
            )
            for index in range(len(batch)):
                yield (
                    torch.from_numpy(costs[index].copy()),
                    torch.from_numpy(c_dist[index].copy()),
                    torch.from_numpy(c_rate[index].copy()),
                )


class QpStatsIterableDataset(ParquetIterableDataset):
    """Stream selected statistic columns as pandas batches."""

    def __init__(
        self,
        parquet_files: list[str],
        row_count: int,
        columns: list[str],
        shuffle_shards: bool = False,
        chunk_size: int = DEFAULT_CHUNK_SIZE,
        seed: int = DEFAULT_SEED,
    ) -> None:
        super().__init__(parquet_files, row_count, shuffle_shards, chunk_size, seed)
        self.columns = columns

    def __iter__(self):
        yield from self._iter_batches(self.columns)
