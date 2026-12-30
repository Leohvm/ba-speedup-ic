#!/usr/bin/python3


import csv
import sys
import math
import scipy
import os
import matplotlib.pyplot as plt
import seaborn as sns
import pandas as pd
from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.ticker import MultipleLocator

assert sys.version_info >= (3, 6)

dict_prune_methods = {
    0: ("#1f77b4", "feste Teilmenge"),  # blue (used)
    1: ("#808080", "SAD"),  # gray (not used)
    2: ("#17becf", "SATD mit Hadamard"),  # orange (used)
    3: ("#9467bd", "Grad SOBEL"),  # green (used)
    4: ("#808080", "Grad PREWITT"),  # gray (not used)
    5: ("#808080", "Grad SOBEL + EV"),  # gray (not used)
    6: ("#808080", "Populäre Modi"),  # gray (not used)
    7: ("#808080", "SAD ohne Rate"),  # gray (not used)
    8: ("#808080", "SATD ohne Rate"),  # gray (not used)
    9: ("#808080", "Mixed SATD/Grad"),  # gray (not used)
    10: ("#808080", "gelernte Kosten SATD"),  # gray (not used)
    11: ("#d62728", "gelernte Lambda SATD"),  # red (used)
    13: ("#ff2abf", "gelernte Matrix mit ungeordneter Hadamard"),  # purple (used)
    14: ("#ff7f0e", "SATD mit DCT-2"),  # cyan (used)
    15: ("#2ca02c", "gelernte Matrix mit sequenter Hadamard"),  # pink (used)
}

marked_points = []


def getDensePoints(x, y, dydx, stepX):
    chs = scipy.interpolate.CubicHermiteSpline(x, y, dydx)
    numPoints = max(10, round((x[1] - x[0]) / stepX))
    actualStep = (x[1] - x[0]) / (numPoints - 1)
    dense = {
        float(x[0] + i * actualStep): float(chs(x[0] + i * actualStep))
        for i in range(numPoints)
    }
    return dense


def calcAreaPCHIP(x, y, dydx, evalPoints):
    if evalPoints[1] <= evalPoints[0]:
        return 0.0

    chs = scipy.interpolate.CubicHermiteSpline(x, y, dydx)
    ad = chs.antiderivative()
    return ad(evalPoints[1]) - ad(evalPoints[0])


def calcAreaSciPy(logRate, logDist, d, minDist, maxDist):
    numPts = len(logRate)
    areas = [0.0] * (numPts - 1)

    for i in range(numPts - 1):
        areas[i] = calcAreaPCHIP(
            logDist[i : i + 2],
            logRate[i : i + 2],
            d[i : i + 2],
            (max(minDist, logDist[i]), min(maxDist, logDist[i + 1])),
        )

    return [float(x) for x in areas]


def getBDPoints(rate, dist):
    assert len(rate) > 0 and len(dist) == len(rate)

    rate, dist = BDRate.sortOps(rate, dist)
    numPts = len(rate)

    if numPts < 4:
        rate = [math.log10(x) for x in rate]
        return [dist, rate]

    bdr = BDRate()
    logRate, logDist, _, _, d = bdr.prepareArea(rate, dist)
    distStep = (max(logDist) - min(logDist)) / 200
    dense = {}

    for i in range(numPts - 1):
        dp = getDensePoints(
            logDist[i : i + 2], logRate[i : i + 2], d[i : i + 2], distStep
        )
        dense.update(dp)

    denseSorted = [(x, dense[x]) for x in sorted(dense.keys())]
    return [x for x in zip(*denseSorted)]


class BDRate:
    def __init__(self):
        self._refDist = []
        self._refRate = []
        self._tgtDist = []
        self._tgtRate = []

    def getMinMaxDist(self):
        return max(min(self._refDist), min(self._tgtDist)), min(
            max(self._refDist), max(self._tgtDist)
        )

    @staticmethod
    def sortOps(rate, dist):
        paired = sorted(zip(dist, rate), reverse=True)
        dist, rate = zip(*paired)
        return list(rate), list(dist)

    def getBDRate(self):
        assert len(self._refRate) > 0 and len(self._tgtRate) > 0
        assert len(self._refDist) == len(self._refRate)
        assert len(self._tgtDist) == len(self._tgtRate)

        self._refRate, self._refDist = BDRate.sortOps(self._refRate, self._refDist)
        self._tgtRate, self._tgtDist = BDRate.sortOps(self._tgtRate, self._tgtDist)

        minDist, maxDist = self.getMinMaxDist()

        vA = self.calcArea(self._refRate, self._refDist, minDist, maxDist)
        vB = self.calcArea(self._tgtRate, self._tgtDist, minDist, maxDist)
        avg = (vB - vA) / (maxDist - minDist)

        return (10.0**avg - 1.0) * 100.0

    @staticmethod
    def prepareArea(rates, dists):
        if len(rates) != len(dists):
            raise ValueError("Rates and distortions must have equal lengths")

        if len(rates) < 2:
            raise ValueError("At least two points are required")

        logRate = [math.log10(rate) for rate in reversed(rates)]
        logDist = list(reversed(dists))

        H = [logDist[i + 1] - logDist[i] for i in range(len(logDist) - 1)]

        if any(step <= 0 for step in H):
            raise ValueError(
                f"Distortion values must be strictly increasing after sorting: {logDist}"
            )

        delta = [(logRate[i + 1] - logRate[i]) / H[i] for i in range(len(H))]

        # SciPy's PCHIP sets derivatives to zero around flat or
        # non-monotonic sections instead of dividing by zero.
        interpolator = scipy.interpolate.PchipInterpolator(logDist, logRate)
        d = interpolator.derivative()(logDist).tolist()

        return logRate, logDist, H, delta, d

    def calcArea(self, rates, dists, minDist, maxDist):
        numPts = len(rates)
        logRate, logDist, H, delta, d = self.prepareArea(rates, dists)
        areas = calcAreaSciPy(logRate, logDist, d, minDist, maxDist)

        b = [0.0] * (numPts - 1)
        c = [0.0] * (numPts - 1)

        for i in range(numPts - 1):
            c[i] = (3 * delta[i] - 2 * d[i] - d[i + 1]) / H[i]
            b[i] = (d[i] - 2 * delta[i] + d[i + 1]) / (H[i] ** 2)

        result = 0.0

        for i in range(numPts - 1):
            s0 = max(logDist[i], minDist)
            s1 = min(logDist[i + 1], maxDist)
            s0 = min(s0, s1)  # ensure s0 ≤ s1
            t0 = s0 - logDist[i]
            t1 = s1 - logDist[i]

            if t1 > t0:
                res = (t1 - t0) * logRate[i]
                res += (t1**2 - t0**2) * d[i] / 2
                res += (t1**3 - t0**3) * c[i] / 3
                res += (t1**4 - t0**4) * b[i] / 4
                result += res
                assert (
                    abs(res - areas[i]) < 0.01
                ), "Error: Mismatch in area calculation."

        return result

    @staticmethod
    def pchipend(h1, h2, del1, del2):
        d = ((2 * h1 + h2) * del1 - h1 * del2) / (h1 + h2)

        if d * del1 < 0:
            return 0.0
        if del1 * del2 < 0 and abs(d) > abs(3 * del1):
            return 3 * del1

        return d


def readFile(filepath) -> tuple[list[float], list[float], list[float]]:
    r = []
    d = []
    t = []
    with open(filepath, "r") as file:
        for line in file:
            entries = line.split()
            r.append(float(entries[1]))
            d.append(float(entries[3]))
            t.append(float(entries[7]))
    return r, d, t


def calcBDRate(
    refData: tuple[list[float], list[float], list[float]],
    testData: tuple[list[float], list[float], list[float]],
):
    bd = BDRate()
    bd._refRate = refData[0]
    bd._refDist = refData[1]
    refAvgTimes = refData[2]
    bd._tgtRate = testData[0]
    bd._tgtDist = testData[1]
    testAvgTimes = testData[2]

    singleTimeSavings = 0
    for refTime, testTime in zip(refAvgTimes, testAvgTimes):
        if refTime > 0:
            singleTimeSavings += (refTime - testTime) / refTime
        else:
            raise ValueError(
                "Reference time must be greater than zero to calculate time savings."
            )
    singleTimeSavings /= len(refAvgTimes)  # arithmetic mean
    singleTimeSavings *= 100  # Convert to percentage

    allTimeSavings = (sum(refAvgTimes) - sum(testAvgTimes)) / sum(
        refAvgTimes
    )  # arithmetic mean
    if sum(refAvgTimes) == 0:
        allTimeSavings = 0

    geoMeanTimeRatio = (
        math.exp(
            sum(math.log(x / y) for x, y in zip(refAvgTimes, testAvgTimes) if y > 0)
            / len(testAvgTimes)
        )
        if all(y > 0 for y in testAvgTimes)
        else 0
    )

    bdrate = bd.getBDRate()
    return bdrate, singleTimeSavings, allTimeSavings, geoMeanTimeRatio


def get_file_list(directory):
    """Return sorted list of regular files in a directory."""
    return sorted(
        f for f in os.listdir(directory) if os.path.isfile(os.path.join(directory, f))
    )


def validate_directories(dir_datas, num_prune):
    """Ensure all test directories contain the same files as ref_dir."""
    infos = []
    for dir_data in dir_datas:
        files = get_file_list(dir_data)
        dir_name = os.path.basename(os.path.normpath(dir_data))

        num_files_per_img = len(files) // 25
        print(f"Expected number of files per image: {num_files_per_img}")
        # Checks if files with same 10 characters have 67%mode files, if not, it will raise an error.
        i = 0
        imges = []
        img = []
        for file in files:
            if i % num_files_per_img == 0:
                file_prefix = file[:15]
                if i != 0:
                    print(f"Files for {file_prefix}: {img}")
                    img.sort()
                    imges.append(img)
                    img = []

            if not file.startswith(file_prefix):
                raise RuntimeError(
                    f"{dir_data}: {file} does not match expected prefix {file_prefix}"
                )
            img.append(file)
            i += 1
        if i % num_files_per_img != 0:
            raise RuntimeError(
                f"{dir_data}: {i} files, expected a multiple of {num_files_per_img}"
            )
        infos.append(imges)
        return infos


def validate_directories2(dir_datas, num_prune):
    first_dir_data = dir_datas[0]
    files = get_file_list(first_dir_data)
    num_files_per_img = len(files) // 25
    print(f"Expected number of files per image: {num_files_per_img}")

    imgs = []
    for i in range(25):  # all 25 imgs
        img = []
        for j in range(num_prune):  # all given prune modes
            prune = []
            files = get_file_list(dir_datas[j])
            num_files_per_img = len(files) // 25
            for z in range(i * num_files_per_img, (i + 1) * num_files_per_img):
                prune.append(files[z])
            if len(prune) != num_files_per_img:
                raise RuntimeError(
                    f"{dir_datas[j]}: img: {i} prune: {j} files, expected {num_files_per_img}, but found {len(prune)}!"
                )
            img.append(prune)
        imgs.append(img)
    return imgs


def validate_file(file_path):
    """Check if a file exists and is readable. Also checks if the file has the correct format (4 columns)."""
    if not os.path.isfile(file_path):
        raise RuntimeError(f"File {file_path} does not exist.")
    if not os.access(file_path, os.R_OK):
        raise RuntimeError(f"File {file_path} is not readable.")
    # Check the format of the file (columns) TODO: Implement format check if needed


def compare_file(ref_file, test_file, path_dir):
    """Compare one file and return metrics."""
    ref_file_path = os.path.join(path_dir, ref_file)
    test_file_path = os.path.join(path_dir, test_file)
    # Validate both files
    validate_file(ref_file_path)
    validate_file(test_file_path)
    # Read data from both files
    ref_data = readFile(ref_file_path)
    test_data = readFile(test_file_path)
    # Calculate BDRate and other metrics
    return calcBDRate(ref_data, test_data)


def saves_results(
    bdrates, time_ratios, num_modes, dir_data, prune_index, ax1, ax2, ax3
):
    """Saves BDRate vs Time Ratio, encoding time, and geometric mean encoding time for each test directory."""
    os.makedirs(f"{dir_data}../../_plots/", exist_ok=True)
    plot_BDRate_vs_geoMeanEncTime(
        bdrates, [x[2] for x in time_ratios], prune_index, ax1
    )
    plot_BDRate_vs_TimeSavings(bdrates, [x[0] for x in time_ratios], prune_index, ax2)
    plot_BDRate_vs_NumModes(bdrates, num_modes, prune_index, ax3)
    plot_zero_line(ax1, 0, 0)
    plot_zero_line(ax2, 0, 0)
    points_to_mark = marked_points
    plot_mark_points(
        ax1, [x[2] for x in time_ratios], bdrates, num_modes, points_to_mark
    )
    plot_mark_points(
        ax2, [x[0] for x in time_ratios], bdrates, num_modes, points_to_mark
    )


def plot_BDRate_vs_TimeSavings(bdrates, time_ratios, prune_index, ax_p):
    """Saves BDRate vs Time Savings for each test directory."""
    sns.lineplot(
        x=time_ratios,
        y=bdrates,
        color=dict_prune_methods[prune_index][0],
        label=f"prune = {dict_prune_methods[prune_index][1]}",
        ax=ax_p,
    )
    # X-axis max 100% Speedup, Y-axis max 20% BDRate increase
    ax_p.set_xlim(right=100)
    # ax_p.set_ylim(top=20)
    ax_p.set_xticks([*ax_p.get_xticks()[1:]])
    ax_p.set_xlabel("Zeitersparnis (%)")
    ax_p.set_ylabel("BDRate (%)")
    ax_p.set_title("BDRate vs Zeitersparnis")
    ax_p.legend(loc="upper right")


def plot_BDRate_vs_geoMeanEncTime(bdrates, geo_mean_enc_times, prune_index, ax_p):
    """Saves BDRate vs Geometric Mean Encoding Time for each test directory."""
    sns.lineplot(
        x=geo_mean_enc_times,
        y=bdrates,
        color=dict_prune_methods[prune_index][0],
        label=f"prune = {dict_prune_methods[prune_index][1]}",
        ax=ax_p,
    )
    ax_p.set_xlim(left=1, right=40)  # Ensure x-axis starts at 1 for acceleration factor
    # ax_p.set_ylim(top=5, bottom=0)
    ax_p.set_xlabel("Beschleunigung mit Faktor (x)")
    ax_p.set_ylabel("BDRate (%)")
    ax_p.set_title("BDRate vs Beschleunigung")
    ax_p.legend(loc="upper left")


def plot_BDRate_vs_NumModes(bdrates, num_modes, prune_index, ax_p: plt.Axes):
    """Saves BDRate vs Number of Modes for each test directory."""
    sns.lineplot(
        x=num_modes,
        y=bdrates,
        color=dict_prune_methods[prune_index][0],
        label=f"prune = {dict_prune_methods[prune_index][1]}",
        ax=ax_p,
    )
    # ax_p.set_ylim(top=5, bottom=0)
    # ax_p.set_xlim(right=20, left=0)
    # ax_p.xaxis.set_major_locator(MultipleLocator(1))

    ax_p.grid(True)
    ax_p.set_xlabel("Anzahl der Kandidaten")
    ax_p.set_ylabel("BDRate (%)")
    ax_p.set_title("BDRate vs Anzahl der Kandidaten")
    ax_p.legend(loc="upper right")


def plot_zero_line(ax, x_line, y_line):
    # Coordinate axes
    ax.axhline(x_line, color="black", linewidth=1)
    ax.axvline(y_line, color="black", linewidth=1)
    ax.grid(True)


def plot_mark_points(ax, x_points, y_points, labels, points_to_mark):
    for x, y, label in zip(x_points, y_points, labels):
        if label in points_to_mark:
            ax.annotate(
                label,
                (x, y),
                textcoords="offset points",
                xytext=(0, 13),
                ha="center",
                fontsize=12,
            )
            ax.plot(x, y, "ro", markersize=8)  # Mark the point with a red dot


def geometric_mean(values):
    if not values:
        raise ValueError("At least one value is required.")
    if any(value <= 0 for value in values):
        raise ValueError("Geometric mean values must be greater than zero.")
    return math.exp(sum(math.log(value) for value in values) / len(values))


def process_files(imgs, dir_datas, num_prune):
    """Run comparisons for all files."""
    csv_rows = []
    prune_methods = [
        int(path_prune.split("_p")[1].split("_")[0]) for path_prune in dir_datas
    ]
    with PdfPages(
        f"{dir_datas[0]}../../_plots/AllplotsAverage.pdf"
    ) as pdf_all_average, PdfPages(
        f"{dir_datas[0]}../../_plots/AllplotsGeoMean.pdf"
    ) as pdf_all_1, PdfPages(
        f"{dir_datas[0]}../../_plots/AllplotsSpeedup.pdf"
    ) as pdf_all_2, PdfPages(
        f"{dir_datas[0]}../../_plots/AllplotsModes.pdf"
    ) as pdf_all_3:
        for img in imgs:
            img_str = img[0][0].split("_")[
                0
            ]  # Use string till first underscore as the image identifier
            print(f"\n=== {img_str} ===")
            with PdfPages(
                f"{dir_datas[0]}../../_plots/plotsGeoMean{img_str}.pdf"
            ) as pdf_single_1, PdfPages(
                f"{dir_datas[0]}../../_plots/plotsSpeedup{img_str}.pdf"
            ) as pdf_single_2, PdfPages(
                f"{dir_datas[0]}../../_plots/plotsModes{img_str}.pdf"
            ) as pdf_single_3:
                fig1, ax1 = plt.subplots(figsize=(10, 6))
                fig2, ax2 = plt.subplots(figsize=(10, 6))
                fig3, ax3 = plt.subplots(figsize=(10, 6))
                for index, prune in enumerate(img):
                    path_prune = dir_datas[index]
                    print(f"\n--- Processing Prune Method: {path_prune} ---")
                    prune_method = int(
                        path_prune.split("_p")[1].split("_")[0]
                    )  # Get the last part of the path as prune method (.../SELECTED_p?_m5_t1/dat/)
                    print(f"\n--- Prune Method: {prune_method} ---")
                    list_bdrate = []
                    list_time_ratio = []
                    list_num_modes = []
                    image_prefix = os.path.basename(prune[0]).rsplit("_modes", 1)[0]
                    refrence_file = os.path.abspath(
                        os.path.join(
                            os.path.dirname(__file__),
                            "..",
                            "dat",
                            "SELECTED_p0_m5_t2",
                            "dat",
                            f"{image_prefix}_modes67.dat",
                        )
                    )
                    print(f"Reference file: {refrence_file}")
                    for test_file in prune:
                        bdrate, singleTimeSavings, allTimeSavings, geoMeanTimeRatio = (
                            compare_file(refrence_file, test_file, path_prune)
                        )
                        num_modes = int(
                            os.path.basename(test_file)
                            .split("/")[-1]
                            .split(".")[0]
                            .split("modes")[-1]
                        )
                        print(
                            f"{bdrate:8.3f}% @ {singleTimeSavings:8.3f}%   {geoMeanTimeRatio:8.3f}s , NumModes: {num_modes}"
                        )  # Print only the last part of the path name as mode
                        csv_rows.append(
                            [
                                img_str,
                                num_modes,
                                prune_method,
                                f"{bdrate:.3f}",
                                f"{singleTimeSavings:.3f}",
                                f"{geoMeanTimeRatio:.3f}",
                            ]
                        )
                        list_bdrate.append(bdrate)
                        list_time_ratio.append(
                            (singleTimeSavings, allTimeSavings, geoMeanTimeRatio)
                        )
                        list_num_modes.append(num_modes)
                    # Plotting
                    saves_results(
                        list_bdrate,
                        list_time_ratio,
                        list_num_modes,
                        dir_datas[0],
                        prune_method,
                        ax1,
                        ax2,
                        ax3,
                    )
                    title1 = ax1.get_title()
                    title2 = ax2.get_title()
                    title3 = ax3.get_title()
                    ax1.set_title(f"{title1}\n Bild: {img_str}")
                    ax2.set_title(f"{title2}\n Bild: {img_str}")
                    ax3.set_title(f"{title3}\n Bild: {img_str}")
                pdf_all_1.savefig(fig1)
                pdf_all_2.savefig(fig2)
                pdf_all_3.savefig(fig3)
                pdf_single_1.savefig(fig1)
                pdf_single_2.savefig(fig2)
                pdf_single_3.savefig(fig3)
                plt.close()

        average_data = {}
        for row in csv_rows:
            key = (int(row[2]), int(row[1]))
            average_data.setdefault(key, []).append(
                (float(row[3]), float(row[4]), float(row[5]))
            )

        fig_average_geo, ax_average_geo = plt.subplots(figsize=(10, 6))
        fig_average_speed, ax_average_speed = plt.subplots(figsize=(10, 6))
        fig_average_modes, ax_average_modes = plt.subplots(figsize=(10, 6))
        for prune_method in prune_methods:
            mode_data = sorted(
                (num_modes, values)
                for (method, num_modes), values in average_data.items()
                if method == prune_method
            )
            if not mode_data:
                continue
            num_modes = [mode for mode, _ in mode_data]
            bdrates = [
                100 * (geometric_mean([1 + value[0] / 100 for value in values]) - 1)
                for _, values in mode_data
            ]
            time_savings = [
                sum(value[1] for value in values) / len(values)  # arithmetic mean
                for _, values in mode_data
            ]
            acceleration_factors = [
                geometric_mean([value[2] for value in values])
                for _, values in mode_data
            ]
            plot_BDRate_vs_geoMeanEncTime(
                bdrates, acceleration_factors, prune_method, ax_average_geo
            )
            plot_BDRate_vs_TimeSavings(
                bdrates, time_savings, prune_method, ax_average_speed
            )
            plot_BDRate_vs_NumModes(bdrates, num_modes, prune_method, ax_average_modes)
            for axis, x_values in (
                (ax_average_geo, acceleration_factors),
                (ax_average_speed, time_savings),
            ):
                plot_zero_line(axis, 0, 0)
                plot_mark_points(axis, x_values, bdrates, num_modes, marked_points)
        for axis in (ax_average_geo, ax_average_speed, ax_average_modes):
            axis.set_title(f"{axis.get_title()}\nMittelwert über alle Bilder")
        pdf_all_average.savefig(fig_average_geo)
        pdf_all_average.savefig(fig_average_speed)
        pdf_all_average.savefig(fig_average_modes)
        plt.close(fig_average_geo)
        plt.close(fig_average_speed)
        plt.close(fig_average_modes)

    csv_path = os.path.normpath(
        os.path.join(
            dir_datas[0],
            "../../_comparison",
            f"p{'-p'.join(map(str, prune_methods))}-data.csv",
        )
    )
    os.makedirs(os.path.dirname(csv_path), exist_ok=True)
    csv_rows.sort(key=lambda row: (row[0], row[1]))
    with open(csv_path, "w", newline="", encoding="utf-8") as csv_file:
        writer = csv.writer(csv_file)
        writer.writerow(
            [
                "Sequence",
                "Candidates/NumModes",
                "Prune Method",
                "BD-Rate (%)",
                "Zeitersparnis (%)",
                "Beschleunigungsfaktor",
            ]
        )
        writer.writerows(csv_rows)
    print(f"Wrote {len(csv_rows)} rows to {csv_path}")


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} DIR_DATA [DIR_DATA2 ...]")
        sys.exit(1)
    dir_data = sys.argv[1:]

    num_prune = len(dir_data)

    print(f"Processing directory: {dir_data}")
    imges = validate_directories2(dir_data, num_prune)
    print(f"Found {len(imges[0][0])} sets of files to compare.")
    process_files(imges, dir_data, num_prune)
    print("Processing complete. Plots saved in the '_plots' directory.")


if __name__ == "__main__":
    main()
