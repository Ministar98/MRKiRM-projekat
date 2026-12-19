
import argparse
import csv
import math
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt


PROJECT_ROOT = Path(__file__).resolve().parent.parent
RESULTS_DIR = PROJECT_ROOT / "build" / "BenchmarkResults"

PROTOCOLS = ("IPv4", "IPv6")
MODES = ("unlimited", "per-connection", "global")
FILES = ("OneMiB", "FiveMiB", "TenMiB")
CONNECTIONS = (1, 2, 4, 8, 16)

FILE_SIZES = {
    "OneMiB": 1048576,
    "FiveMiB": 5242880,
    "TenMiB": 10485760,
}

MODE_LABELS = {
    "unlimited": "Unlimited",
    "per-connection": "Per Connection",
    "global": "Global",
}


def parse_arguments():
    parser = argparse.ArgumentParser(
        description="Analyze Fast Downloader performance measurements."
    )

    parser.add_argument(
        "--input",
        type=Path,
        help="Path to the raw benchmark CSV file."
    )

    parser.add_argument(
        "--repetitions",
        type=int,
        default=3
    )

    return parser.parse_args()


def find_latest_measurements():
    candidates = list(
        RESULTS_DIR.glob("PerformanceMeasurements_*.csv")
    )

    if not candidates:
        raise FileNotFoundError(
            "No performance measurement CSV files found."
        )

    return max(
        candidates,
        key=lambda path: path.stat().st_mtime
    )


def load_measurements(path, repetitions):
    groups = defaultdict(list)
    measurement_ids = set()
    repetition_keys = set()
    configured_rates = set()

    with path.open(
        "r",
        encoding="utf-8-sig",
        newline=""
    ) as source:

        reader = csv.DictReader(source)

        for row in reader:
            number = int(row["Measurement"])

            if number in measurement_ids:
                raise ValueError(
                    f"Duplicate measurement: {number}"
                )

            measurement_ids.add(number)

            if row["Status"] != "PASS":
                raise ValueError(
                    f"Failed measurement: {number}"
                )

            for field in (
                "IntegrityValid",
                "CleanupValid",
                "CompletionReported",
                "TimingValid",
            ):
                if row[field].lower() != "true":
                    raise ValueError(
                        f"Invalid {field}: measurement {number}"
                    )

            if (
                int(row["ExitCode"]) != 0
                or row["TimedOut"].lower() != "false"
            ):
                raise ValueError(
                    f"Invalid process result: {number}"
                )

            protocol = row["Protocol"]
            mode = row["Mode"]
            file_id = row["FileId"]
            connections = int(row["Connections"])
            repetition = int(row["Repetition"])
            file_size = int(row["FileSizeBytes"])
            rate = int(row["RateKiBPerSecond"])

            if protocol not in PROTOCOLS:
                raise ValueError("Invalid protocol.")

            if mode not in MODES:
                raise ValueError("Invalid server mode.")

            if file_id not in FILES:
                raise ValueError("Invalid file identifier.")

            if connections not in CONNECTIONS:
                raise ValueError("Invalid connection count.")

            if not 1 <= repetition <= repetitions:
                raise ValueError("Invalid repetition number.")

            if file_size != FILE_SIZES[file_id]:
                raise ValueError("Invalid file size.")

            if mode == "unlimited":
                if rate != 0:
                    raise ValueError("Invalid unlimited rate.")
            else:
                if not 4 <= rate <= 1024:
                    raise ValueError("Invalid configured rate.")

                configured_rates.add(rate)

            elapsed = float(row["ElapsedSeconds"])
            throughput = float(
                row["ThroughputKiBPerSecond"]
            )

            if not math.isfinite(elapsed) or elapsed <= 0:
                raise ValueError("Invalid elapsed time.")

            if not math.isfinite(throughput) or throughput <= 0:
                raise ValueError("Invalid throughput.")

            expected_throughput = (
                file_size / 1024.0 / elapsed
            )

            if not math.isclose(
                throughput,
                expected_throughput,
                rel_tol=0.001
            ):
                raise ValueError(
                    f"Inconsistent throughput: {number}"
                )

            key = (
                protocol,
                mode,
                file_id,
                connections
            )

            repetition_key = key + (repetition,)

            if repetition_key in repetition_keys:
                raise ValueError(
                    f"Duplicate repetition: {repetition_key}"
                )

            repetition_keys.add(repetition_key)

            groups[key].append({
                "elapsed": elapsed,
                "throughput": throughput,
                "rate": rate,
            })

    expected_groups = (
        len(PROTOCOLS)
        * len(MODES)
        * len(FILES)
        * len(CONNECTIONS)
    )

    expected_measurements = (
        expected_groups * repetitions
    )

    if len(measurement_ids) != expected_measurements:
        raise ValueError(
            f"Expected {expected_measurements} measurements, "
            f"found {len(measurement_ids)}."
        )

    if len(groups) != expected_groups:
        raise ValueError(
            f"Expected {expected_groups} groups, "
            f"found {len(groups)}."
        )

    if len(configured_rates) != 1:
        raise ValueError(
            "Inconsistent configured rate limits."
        )

    for key, samples in groups.items():
        if len(samples) != repetitions:
            raise ValueError(
                f"Incomplete measurement group: {key}"
            )

    return groups


def calculate_statistics(groups):
    results = []

    for protocol in PROTOCOLS:
        for mode in MODES:
            for file_id in FILES:

                baseline_key = (
                    protocol,
                    mode,
                    file_id,
                    1
                )

                baseline_time = statistics.mean(
                    sample["elapsed"]
                    for sample in groups[baseline_key]
                )

                for connections in CONNECTIONS:
                    key = (
                        protocol,
                        mode,
                        file_id,
                        connections
                    )

                    samples = groups[key]

                    times = [
                        sample["elapsed"]
                        for sample in samples
                    ]

                    speeds = [
                        sample["throughput"]
                        for sample in samples
                    ]

                    mean_time = statistics.mean(times)
                    mean_speed = statistics.mean(speeds)

                    time_stddev = (
                        statistics.stdev(times)
                        if len(times) > 1
                        else 0.0
                    )

                    speed_stddev = (
                        statistics.stdev(speeds)
                        if len(speeds) > 1
                        else 0.0
                    )

                    speedup = baseline_time / mean_time

                    efficiency = (
                        speedup / connections * 100.0
                    )

                    results.append({
                        "Protocol": protocol,
                        "Mode": mode,
                        "FileId": file_id,
                        "FileSizeBytes": FILE_SIZES[file_id],
                        "Connections": connections,
                        "Repetitions": len(samples),
                        "RateKiBPerSecond": samples[0]["rate"],
                        "MeanTimeSeconds": mean_time,
                        "MinTimeSeconds": min(times),
                        "MaxTimeSeconds": max(times),
                        "TimeStdDevSeconds": time_stddev,
                        "MeanThroughputKiBPerSecond": mean_speed,
                        "ThroughputStdDevKiBPerSecond": speed_stddev,
                        "Speedup": speedup,
                        "EfficiencyPercent": efficiency,
                    })

    return results


def export_summary(results, output_directory):
    path = output_directory / "PerformanceSummary.csv"

    with path.open(
        "w",
        encoding="utf-8-sig",
        newline=""
    ) as destination:

        writer = csv.DictWriter(
            destination,
            fieldnames=list(results[0].keys())
        )

        writer.writeheader()
        writer.writerows(results)

    print(f"Summary saved: {path}")


def select_results(results, protocol, mode, file_id):
    return sorted(
        (
            row for row in results
            if row["Protocol"] == protocol
            and row["Mode"] == mode
            and row["FileId"] == file_id
        ),
        key=lambda row: row["Connections"]
    )


def configure_plot(title, ylabel):
    plt.title(title)
    plt.xlabel("Parallel TCP connections")
    plt.ylabel(ylabel)
    plt.xticks(CONNECTIONS)
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()


def save_plot(directory, filename):
    path = directory / filename

    plt.savefig(path, dpi=200, bbox_inches="tight")
    plt.close()

    print(f"Chart saved: {path}")


def generate_mode_comparison(
    results,
    output_directory,
    protocol,
    file_id
):
    metrics = (
        (
            "MeanTimeSeconds",
            "TimeStdDevSeconds",
            "Download time (s)",
            "DownloadTime"
        ),
        (
            "MeanThroughputKiBPerSecond",
            "ThroughputStdDevKiBPerSecond",
            "Throughput (KiB/s)",
            "Throughput"
        ),
        (
            "Speedup",
            None,
            "Speedup factor",
            "Speedup"
        ),
        (
            "EfficiencyPercent",
            None,
            "Parallel efficiency (%)",
            "Efficiency"
        ),
    )

    for metric, deviation, ylabel, filename in metrics:
        plt.figure(figsize=(9, 5))

        for mode in MODES:
            rows = select_results(
                results,
                protocol,
                mode,
                file_id
            )

            x = [
                row["Connections"]
                for row in rows
            ]

            y = [
                row[metric]
                for row in rows
            ]

            if deviation is not None:
                errors = [
                    row[deviation]
                    for row in rows
                ]

                plt.errorbar(
                    x,
                    y,
                    yerr=errors,
                    marker="o",
                    capsize=4,
                    label=MODE_LABELS[mode]
                )
            else:
                plt.plot(
                    x,
                    y,
                    marker="o",
                    label=MODE_LABELS[mode]
                )

        if metric == "Speedup":
            plt.plot(
                CONNECTIONS,
                CONNECTIONS,
                linestyle="--",
                label="Ideal linear speedup"
            )

        if metric == "EfficiencyPercent":
            plt.axhline(
                100,
                linestyle="--",
                label="Ideal efficiency"
            )

        configure_plot(
            f"{filename} - {protocol} - {file_id}",
            ylabel
        )

        save_plot(
            output_directory,
            f"{filename}_{protocol}_{file_id}.png"
        )


def generate_protocol_comparison(
    results,
    output_directory,
    mode,
    file_id
):
    plt.figure(figsize=(9, 5))

    for protocol in PROTOCOLS:
        rows = select_results(
            results,
            protocol,
            mode,
            file_id
        )

        plt.errorbar(
            [row["Connections"] for row in rows],
            [
                row["MeanThroughputKiBPerSecond"]
                for row in rows
            ],
            yerr=[
                row["ThroughputStdDevKiBPerSecond"]
                for row in rows
            ],
            marker="o",
            capsize=4,
            label=protocol
        )

    configure_plot(
        f"IPv4 vs IPv6 - {MODE_LABELS[mode]} - {file_id}",
        "Throughput (KiB/s)"
    )

    save_plot(
        output_directory,
        f"ProtocolComparison_{mode}_{file_id}.png"
    )


def generate_file_size_comparison(
    results,
    output_directory,
    protocol,
    mode
):
    plt.figure(figsize=(9, 5))

    for file_id in FILES:
        rows = select_results(
            results,
            protocol,
            mode,
            file_id
        )

        plt.errorbar(
            [row["Connections"] for row in rows],
            [row["MeanTimeSeconds"] for row in rows],
            yerr=[
                row["TimeStdDevSeconds"]
                for row in rows
            ],
            marker="o",
            capsize=4,
            label=file_id
        )

    configure_plot(
        f"File size comparison - "
        f"{protocol} - {MODE_LABELS[mode]}",
        "Download time (s)"
    )

    save_plot(
        output_directory,
        f"FileSizeComparison_{protocol}_{mode}.png"
    )


def generate_charts(results, output_directory):
    for protocol in PROTOCOLS:
        for file_id in FILES:
            generate_mode_comparison(
                results,
                output_directory,
                protocol,
                file_id
            )

    for mode in MODES:
        for file_id in FILES:
            generate_protocol_comparison(
                results,
                output_directory,
                mode,
                file_id
            )

    for protocol in PROTOCOLS:
        for mode in MODES:
            generate_file_size_comparison(
                results,
                output_directory,
                protocol,
                mode
            )


def main():
    args = parse_arguments()

    if not 1 <= args.repetitions <= 10:
        raise ValueError(
            "Repetitions must be between 1 and 10."
        )

    input_path = (
        args.input.resolve()
        if args.input is not None
        else find_latest_measurements()
    )

    print("========================================")
    print("Fast Downloader - Performance Analysis")
    print("========================================")
    print(f"Input: {input_path}")

    groups = load_measurements(
        input_path,
        args.repetitions
    )

    results = calculate_statistics(groups)

    output_directory = (
        input_path.parent
        / f"Analysis_{input_path.stem}"
    )

    output_directory.mkdir(
        parents=True,
        exist_ok=True
    )

    charts_directory = output_directory / "Charts"

    charts_directory.mkdir(
        parents=True,
        exist_ok=True
    )

    export_summary(
        results,
        output_directory
    )

    generate_charts(
        results,
        charts_directory
    )

    print("========================================")
    print(f"Measurement groups: {len(results)}")
    print(f"Output directory: {output_directory}")
    print("Performance analysis completed.")
    print("========================================")

    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())

    except Exception as error:
        print(f"[ERROR] {error}")
        raise SystemExit(1)
