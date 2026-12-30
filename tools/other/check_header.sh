#!/usr/bin/env bash
# pos_x,pos_y,mode,qp,costs,block_0_0,block_1_0,block_2_0,block_3_0,block_4_0,block_5_0,block_6_0,block_7_0,block_0_1,block_1_1,block_2_1,block_3_1,block_4_1,block_5_1,block_6_1,block_7_1,block_0_2,block_1_2,block_2_2,block_3_2,block_4_2,block_5_2,block_6_2,block_7_2,block_0_3,block_1_3,block_2_3,block_3_3,block_4_3,block_5_3,block_6_3,block_7_3,block_0_4,block_1_4,block_2_4,block_3_4,block_4_4,block_5_4,block_6_4,block_7_4,block_0_5,block_1_5,block_2_5,block_3_5,block_4_5,block_5_5,block_6_5,block_7_5,block_0_6,block_1_6,block_2_6,block_3_6,block_4_6,block_5_6,block_6_6,block_7_6,block_0_7,block_1_7,block_2_7,block_3_7,block_4_7,block_5_7,block_6_7,block_7_7
set -u

usage() {
	printf 'Usage: %s CSV_DIRECTORY [HEADER_LINES]\n' "$0" >&2
}

if [[ $# -lt 1 || $# -gt 2 || ! -d $1 ]]; then
	usage
	exit 2
fi

directory=$1
lines=${2:-1}
if [[ ! $lines =~ ^[1-9][0-9]*$ ]]; then
	printf 'HEADER_LINES must be a positive integer.\n' >&2
	usage
	exit 2
fi

reference=$(mktemp) || exit 2
current=$(mktemp) || { rm -f -- "$reference"; exit 2; }
combined=$(mktemp) || { rm -f -- "$reference" "$current"; exit 2; }
trap 'rm -f -- "$reference" "$current" "$combined"' EXIT

first_file=
count=0
fixed=0
while IFS= read -r -d '' file; do
	if ! head -n "$lines" -- "$file" > "$current"; then
		printf 'Cannot read file: %s\n' "$file" >&2
		exit 2
	fi

	if (( count == 0 )); then
		cp -- "$current" "$reference" || exit 2
		first_file=$file
	elif ! cmp -s -- "$reference" "$current"; then
		if ! cat -- "$reference" "$file" > "$combined"; then
			printf 'Cannot add header to file: %s\n' "$file" >&2
			exit 2
		fi
		if ! cat -- "$combined" > "$file"; then
			printf 'Cannot write file: %s\n' "$file" >&2
			exit 2
		fi
		printf 'Added header from %s to %s\n' "$first_file" "$file" >&2
		((fixed += 1))
	fi
	((count += 1))
done < <(find "$directory" -type f -iname '*.csv' -print0)

if (( count == 0 )); then
	printf 'No files found in: %s\n' "$directory" >&2
	exit 2
fi

if (( fixed == 0)); then
	printf 'All %d CSV file headers match (first %s line(s)).\n' "$count" "$lines"
else
	printf 'Added missing headers to %d of %d CSV files (from %s).\n' "$fixed" "$count" "$first_file"
fi
