# *Love in Disguise* Sprinkler Scene

For this project we are simulating sprinklers in 3d inspired by the 2026 Korean Drama *Love in Disguise*. The project will simulate thousands of water droplets using particle physics and use parallel computing to improve performance. The final result will be an animated romantic scene with synchronized sprinklers and realistic water movement.

Inspiration Scene:
<img width="1470" height="664" alt="Screenshot 2026-11-30 at 2 51 26 AM 1" src="https://github.com/user-attachments/assets/71fbaf2b-8ff6-4328-8f65-f61e80a2880c" />

Our current rendered scene:

https://github.com/user-attachments/assets/2fb20459-8db7-406c-bed1-89b7f1d888e3

We currently have six sprinklers that launch water in the shape of a heart. The sprinklers use particle physics to simulate real water droplets. 

## Build

Requirements: CMake 3.16 or newer and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build
./scripts/run.sh
```

OpenMP and OpenGL integration can be enabled independently when their development libraries are available:

```sh
cmake -S . -B build -DSPRINKLER_ENABLE_OPENMP=ON -DSPRINKLER_ENABLE_OPENGL=ON
cmake --build build
```

On macOS, Apple Clang may require a separate OpenMP installation and a compiler configured to find it. OpenGL windowing and model loading dependencies have not yet been selected.

## Layout

- `src/` and `include/`: application source and headers
- `assets/models/`: character and scene models
- `assets/shaders/`: rendering shaders
- `benchmarks/`: particle update benchmark source
- `results/`: generated videos and Slurm output

The current prototype renders two ballistic streams per sprinkler, projected into 2D. Sprinkler emission and particle physics updates use OpenMP; other scene and pixel rendering work remains serial.

## Compare serial and parallel particle performance

Run the particle update benchmark across larger workloads:

```sh
OMP_NUM_THREADS=4 bash scripts/benchmark_particles.sh
```

This benchmark calls the same ballistic integration function used by the scene, with identical initial particles in serial and OpenMP runs. It tests 1,000, 5,000, 10,000, and 50,000 particles by default, at thread counts from one through `OMP_NUM_THREADS`. Output is CSV with median update time, speedup (`serial time / parallel time`), physics steps per second, and an estimated FPS based on the scene's three physics substeps per rendered frame. Note that `parallel_fps_equivalent` / the FPS estimate covers particle updates only, not rendering. Set `PARTICLE_COUNTS` to a comma-separated list, `BENCH_ITERATIONS` for steps per sample, and `BENCH_REPEATS` for repetitions.

On Discovery, submit it from the project directory with:

```sh
sbatch --partition=main --nodes=1 --ntasks=1 --cpus-per-task=4 --mem=2G --time=00:20:00 --wrap='module load gcc/13.3.0; export OMP_NUM_THREADS=$SLURM_CPUS_PER_TASK; bash scripts/benchmark_particles.sh'
```

Example output from a Discovery run (exact timings will vary by node and system load):

![Screenshot of particle benchmark output from a Discovery run](assets/benchmark-run-example.png)

In this run, four threads reduced the 50,000-particle update time from 48.087 ms to 13.539 ms, a 3.55x speedup. One OpenMP thread was slightly slower than serial for the larger counts, showing the overhead of parallel execution when there is no additional concurrency.


## Run and save a video

With a C++17 compiler and FFmpeg installed, run:

```sh
./scripts/run.sh
```

The script builds and runs the sprinkler prototype and writes `results/sprinkler_scene.mp4`, looping the animation for the duration of `assets/models/Love in Disguise OST .m4a` and adding that audio track. It streams generated frames directly to FFmpeg and does not require a display. Running the script again replaces the previous video. FFmpeg must include the `libx264` and AAC encoders; `ffprobe` is also required.

## Submit a job on USC Discovery

Copy the project to Discovery, and make sure a C++17 compiler and FFmpeg with `libx264` are available in your environment. Use `module spider gcc` and `module spider ffmpeg` to check available modules, and load the appropriate modules before submission. If FFmpeg is not available as a module, it must be provided separately. The job inherits your environment by default.

From the project directory, submit the job with:

```sh
./scripts/submit.sh
```

To use a specific project account, run `./scripts/submit.sh --account=YOUR_PROJECT_ID`. Additional `sbatch` options can also be passed to the script. The job requests four CPUs on the `main` partition, 2 GB of memory, and ten minutes. Once it finishes, the video is saved to `results/sprinkler_scene.mp4`; job output and errors are saved to `results/slurm-JOBID.out`. Check progress with `squeue --me`. Each run replaces the same video, so avoid running multiple jobs at once in the same project directory.

Discovery execution has not been tested from this environment. See [USC's running jobs guide](https://www.carc.usc.edu/user-guides/hpc-systems/using-our-hpc-systems/running-jobs) for accounts and job monitoring.

The posed characters from `assets/models/poses.glb` are baked into a static camera-aligned layer using their original relative transforms with a shared rotation about the vertical axis. To rebuild that layer after changing the model or camera, install Python Pillow and run `python3 tools/render_model.py` from the project root. The headless renderer reads the baked layer, so Pillow is not needed on Discovery. The layer uses approximated texture colors and does not depth-sort against the water.

The run script requires an OpenMP-capable C++ compiler and uses four threads by default (or the Slurm CPU allocation). Set `CXX` to select a compiler and `OMP_NUM_THREADS` to set the number of threads. On Discovery, load an OpenMP-capable GCC module before submitting. For example: `CXX=g++ OMP_NUM_THREADS=4 ./scripts/run.sh`.
