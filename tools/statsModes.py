import pandas as pd
import seaborn as sns
import numpy as np
import matplotlib.pyplot as plt

def plot_infos(df : pd.DataFrame):
    print(df.describe())
    df_trans = df.groupby("transId")
    df_pred  = df.groupby("predId")

    # Sort most popular predMode and transMode
    df_pred  = df_pred.size().sort_values(ascending=False)
    df_trans = df_trans.size().sort_values(ascending=False)
    df_pred_c = df_pred.copy()
    # Histogram of  predMode by transMode
    f, ax = plt.subplots(figsize=(12, 7))
    sns.despine(f)
    sns.histplot(df, x="predId", hue="transId", multiple="stack",palette="flare",edgecolor=".3",linewidth=.5)
    plt.title("Distribution of predId by transId")
    plt.xlabel("predId")
    plt.ylabel("Count")
    plt.xticks(rotation=45)
    plt.tight_layout()
    plt.show()

    # print the list with the 15 most popular predMode
    #print("Most popular predId:")
    #print(df_pred.head(15))
    """
    0     17270
    1      7784
    50     4967
    18     3993
    19     2856
    22     2462
    17     1818
    20     1756
    23     1714
    """
    string = df_pred_c.index
    with open("./dat/predId.txt", "w") as f:
        f.write(", ".join(map(str, string)))

def plot_diff_infos(df1: pd.DataFrame, df2: pd.DataFrame):
    # drop columns that are not filename, sumPSNR, encTime and decTime
    df1 = df1[["filename", "sumPSNR", "encTime", "decTime"]]
    df2 = df2[["filename", "sumPSNR", "encTime", "decTime"]]
    # take only unique values of filename
    df1 = df1.drop_duplicates(subset=["filename"])
    df2 = df2.drop_duplicates(subset=["filename"])
    # calulates the difference between sumPSNR, encTime and decTime
    df_diff = df1.merge(df2, on="filename", suffixes=("_f", "_f2"))
    df_diff["sumPSNR_diff"] = df_diff["sumPSNR_f"] - df_diff["sumPSNR_f2"]
    df_diff["encTime_diff"] = df_diff["encTime_f"] - df_diff["encTime_f2"]
    df_diff["decTime_diff"] = df_diff["decTime_f"] - df_diff["decTime_f2"]
    df_diff["speedup_encTime"] = df_diff["encTime_diff"] / df_diff["encTime_f"]

    # Drop the original columns
    df_diff = df_diff.drop(columns=["sumPSNR_f", "sumPSNR_f2", "encTime_f", "encTime_f2", "decTime_f", "decTime_f2"])

    # plot with different colors df1 (red) and df2 (blue)
    plt.figure(figsize=(12, 7))
    sns.regplot(data=df1, x="sumPSNR", y="encTime", scatter_kws={"s": 50}, line_kws={"color": "red"})
    sns.regplot(data=df2, x="sumPSNR", y="encTime", scatter_kws={"s": 50}, line_kws={"color": "red"})
    sns.regplot(data=df1, x="sumPSNR", y="decTime", scatter_kws={"s": 50}, line_kws={"color": "blue"})
    sns.regplot(data=df2, x="sumPSNR", y="decTime", scatter_kws={"s": 50}, line_kws={"color": "blue"})
    plt.title("EncTime vs sumPSNR")
    plt.xlabel("sumPSNR")
    plt.ylabel("EncTime")
    plt.axhline(0, color='red', linestyle='--')
    plt.axvline(0, color='red', linestyle='--')
    plt.tight_layout()
    plt.show()

    # plot the difference of sumPSNR, encTime and decTime
    plt.figure(figsize=(12, 7))
    sns.regplot(data=df_diff, x="sumPSNR_diff", y="encTime_diff", scatter_kws={"s": 50}, line_kws={"color": "red"})
    sns.regplot(data=df_diff, x="sumPSNR_diff", y="decTime_diff", scatter_kws={"s": 50}, line_kws={"color": "blue"})
    plt.title("Difference of EncTime vs Difference of sumPSNR")
    plt.xlabel("Difference of sumPSNR")
    plt.ylabel("Difference of EncTime")
    plt.axhline(0, color='red', linestyle='--')
    plt.axvline(0, color='red', linestyle='--')
    plt.tight_layout()
    plt.show()

    # plot the speedup of encTime
    plt.figure(figsize=(12, 7))
    sns.regplot(data=df_diff, x="sumPSNR_diff", y="speedup_encTime", scatter_kws={"s": 50}, line_kws={"color": "red"})
    plt.title("Speedup of EncTime vs Difference of sumPSNR")
    plt.xlabel("Difference of sumPSNR")
    plt.ylabel("Speedup of EncTime")
    plt.axhline(0, color='red', linestyle='--')
    plt.axvline(0, color='red', linestyle='--')
    plt.tight_layout()
    plt.show()


if __name__ == "__main__":
    df = pd.read_csv("./dat/csv/data_all.csv") # all modes
    df2 = pd.read_csv("./dat/csv/data_all2.csv") # Limited to 7 most popular modes
    plot_infos(df)
    #plot_infos(df2)
    #plot_diff_infos(df, df2)