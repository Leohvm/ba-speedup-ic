import numpy as np
import argparse


def precompute_ara_diagonal(M, p=0.6):
    """
    Precomputes the diagonal elements [ARA^T]_{u,u} for a given block size M
    and correlation coefficient p, as defined in Equation (18)[cite: 13].

    Parameters:
    - M: Block size (e.g., 4, 8, 16, 32)[cite: 11, 13]
    - p: Spatial correlation coefficient (default: 0.6)[cite: 13]

    Returns:
    - ara_diag: 1D numpy array of size M containing [ARA^T]_{u,u}
    """

    # 1. Construct the correlation matrix R (M x M)
    R = np.zeros((M, M))
    for i in range(M):
        for j in range(M):
            R[i, j] = p ** abs(i - j)

    # 2. Construct the DCT transform matrix A (M x M) (DCT-II basis)
    A = np.zeros((M, M))
    for m in range(M):
        for n in range(M):
            # Normalization factor C(n)
            c_n = np.sqrt(1.0 / M) if n == 0 else np.sqrt(2.0 / M)
            A[m, n] = c_n * np.cos((2 * m + 1) * n * np.pi / (2 * M))

    # 3. Compute matrix product: ARA^T
    # A @ R @ A.T performs the matrix multiplications
    ara_matrix = A @ R @ A.T

    # 4. Extract the diagonal components [ARA^T]_{u,u}
    ara_diag = np.diagonal(ara_matrix)

    return ara_diag


def sum_produts_ara_diagonal(M, p=0.6):
    ara_diag = precompute_ara_diagonal(M, p)
    sum = 0.0
    for u in range(M):
        for v in range(M):
            sum += ara_diag[u] * ara_diag[v]
            print(
                f"u={u}, v={v}, ara_diag[u]={ara_diag[u]:.12f}, ara_diag[v]={ara_diag[v]:.12f}, product={ara_diag[u] * ara_diag[v]:.12f}"
            )
            print(f"Current sum: {sum:.12f}")   
    return sum


def main():
    parser = argparse.ArgumentParser(
        description="Print the diagonal of A R A^T for a DCT-II transform."
    )
    parser.add_argument(
        "M",
        nargs="?",
        type=int,
        default=8,
        help="Block size (default: 8)",
    )
    parser.add_argument(
        "--p",
        type=float,
        default=0.6,
        help="Spatial correlation coefficient (default: 0.6).",
    )
    args = parser.parse_args()

    if args.M <= 0:
        parser.error("M must be a positive integer.")
    if not -1 <= args.p <= 1:
        parser.error("p must be between -1 and 1.")

    ara_diag = precompute_ara_diagonal(args.M, args.p)

    print(f"M={args.M}, p={args.p}")
    print("u    [A R A^T]u,u")
    for u, value in enumerate(ara_diag):
        print(f"{u:2d}   {value:.12f}")

    sum = sum_produts_ara_diagonal(args.M, args.p)
    print(f"Sum of products of diagonal elements: {sum:.12f}")


if __name__ == "__main__":
    main()
