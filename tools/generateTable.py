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
    # array of all unique sequences
    unique_sequences = df["Sequence"].drop_duplicates()
    # take 5 samples from the unique sequences
    samples = unique_sequences.sample(n=3, random_state=41)
    # Create a new DataFrame with the sampled sequences
    sampled_df = df[df["Sequence"].isin(samples)]
    # Only keep Candidates/NumModes = 5
    sampled_df = (
        sampled_df[sampled_df["Candidates/NumModes"] == 5]
        .sort_values(by=["Prune Method", "Sequence"])
        .drop(columns=["Candidates/NumModes"])
    )
    print(sampled_df)
    # all sequences with Candidates/NumModes = 5
    mode_five = df[df["Candidates/NumModes"] == 5]
    # calculate the geometric mean of BD-Rate (%) for each prune method
    mean_values_bdrate = mode_five.groupby("Prune Method")["BD-Rate (%)"].apply(
        geometric_mean_BDrate
    )
    mean_values_Zeitersparnis = mode_five.groupby("Prune Method")[
        "Zeitersparnis (%)"
    ].apply(arithmetic_mean)
    mean_values_Beschleunigung = mode_five.groupby("Prune Method")[
        "Beschleunigungsfaktor"
    ].apply(geometric_mean)

    joined_means = pd.concat(
        [mean_values_bdrate, mean_values_Zeitersparnis, mean_values_Beschleunigung],
        axis=1,
    )
    joined_means = joined_means
    print(joined_means)

    # add joined_means to the sampled_df with sequence = "Durchschnitt"
    average_row = pd.DataFrame(
        {
            "Sequence": 3 * ["Durchschnitt"],
            "Prune Method": joined_means.index,
            "BD-Rate (%)": joined_means["BD-Rate (%)"],
            "Zeitersparnis (%)": joined_means["Zeitersparnis (%)"],
            "Beschleunigungsfaktor": joined_means["Beschleunigungsfaktor"],
        }
    )
    sampled_df = pd.concat([sampled_df, average_row], ignore_index=True).sort_values(
        by=["Prune Method", "Sequence"]
    )

    # Change the Prune Method values to their corresponding names
    sampled_df["Prune Method"] = sampled_df["Prune Method"].map(prune_method_dir)

    print(sampled_df)
    sampled_df.to_latex(latex_path, index=False, float_format="%.2f")


if __name__ == "__main__":
    main()
