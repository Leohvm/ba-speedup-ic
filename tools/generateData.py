import math

import pandas as pd

path = "dat/_comparison/p15-p2-p11-data.csv"
latex_path = "dat/_comparison/p15-p2-p11-sampled.tex"

prune_method_dir = {2: "SATD", 11: "Lambda", 15: "Matrix"}


def geometric_mean(values):
    if len(values) == 0:
        raise ValueError("At least one value is required.")
    if any(value <= 0 for value in values):
        raise ValueError("Geometric mean values must be greater than zero.")
    return math.exp(sum(math.log(value) for value in values) / len(values))


def arithmetic_mean(values):
    if len(values) == 0:
        raise ValueError("At least one value is required.")
    return sum(values) / len(values)


def geometric_mean_BDrate(values):
    return 100 * (geometric_mean([1 + value / 100 for value in values]) - 1)


def main():
    df = pd.read_csv(path)
    # modes to print
    nums = [3, 4, 5, 6]
    complete_df = pd.DataFrame()
    for num in nums:
        print(f"Candidates/NumModes = {num}")
        print(df[df["Candidates/NumModes"] == num])
        mode_num = df[df["Candidates/NumModes"] == num]
        # mean values for num
        mean_values_bdrate = mode_num.groupby("Prune Method")["BD-Rate (%)"].apply(
            geometric_mean_BDrate
        )
        mean_values_Zeitersparnis = mode_num.groupby("Prune Method")[
            "Zeitersparnis (%)"
        ].apply(arithmetic_mean)
        mean_values_Beschleunigung = mode_num.groupby("Prune Method")[
            "Beschleunigungsfaktor"
        ].apply(geometric_mean)
        joined_means = pd.concat(
            [mean_values_bdrate, mean_values_Zeitersparnis, mean_values_Beschleunigung],
            axis=1,
        )
        print(joined_means)
        average_row = pd.DataFrame(
            {
                "Candidates/NumModes": num,
                "Prune Method": joined_means.index,
                "BD-Rate (%)": joined_means["BD-Rate (%)"],
                "Zeitersparnis (%)": joined_means["Zeitersparnis (%)"],
                "Beschleunigungsfaktor": joined_means["Beschleunigungsfaktor"],
            }
        )
        complete_df = pd.concat([complete_df, average_row], axis=0)

    # Change the Prune Method values to their corresponding names
    complete_df["Prune Method"] = complete_df["Prune Method"].map(prune_method_dir)

    print(complete_df)
    complete_df.to_latex(latex_path, index=False, float_format="%.3f")


if __name__ == "__main__":
    main()
