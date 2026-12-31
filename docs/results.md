# Benchmark and Verification Results

This page provides the repository's observed benchmark and verification results
in CSV-oriented form. The data is normalized for direct import into LibreOffice
Calc, Microsoft Excel, or a PDF-reporting workflow.

## Machine-readable CSV

The primary export is [results.csv](./results.csv).

CSV import guidance:

- delimiter: comma;
- decimal separator: period;
- text encoding: UTF-8;
- first row: column names;
- one row: one benchmark case and metric.

```csv
benchmark_name,case,execution_path,operation_or_metric,repetitions,operations,measurement_rounds,value,unit,ulp_distance,mismatch_count,pass_status,notes
microbenchmark,primitive operations,Native AVR,ADD,230,230,5,102.591,us,0,,PASS,Loop-carried dependency; median of five rounds
microbenchmark,primitive operations,Sequential FPGA,ADD,230,230,5,97.478,us,0,,PASS,Correct 6.0 plus 3.0 reference
microbenchmark,primitive operations,Batched FPGA,ADD,230,230,5,87.722,us,0,,PASS,Maximum batch 46
microbenchmark,primitive operations,Native AVR,SUB,230,230,5,102.487,us,0,,PASS,Loop-carried dependency; median of five rounds
microbenchmark,primitive operations,Sequential FPGA,SUB,230,230,5,97.478,us,0,,PASS,Correct 6.0 minus 3.0 reference
microbenchmark,primitive operations,Batched FPGA,SUB,230,230,5,87.739,us,0,,PASS,Maximum batch 46
microbenchmark,primitive operations,Native AVR,MUL,230,230,5,108.157,us,0,,PASS,Loop-carried dependency; median of five rounds
microbenchmark,primitive operations,Sequential FPGA,MUL,230,230,5,97.478,us,0,,PASS,Correct 6.0 times 3.0 reference
microbenchmark,primitive operations,Batched FPGA,MUL,230,230,5,87.757,us,0,,PASS,Maximum batch 46
microbenchmark,primitive operations,Native AVR,DIV,230,230,5,228.730,us,0,,PASS,Loop-carried dependency; median of five rounds
microbenchmark,primitive operations,Sequential FPGA,DIV,230,230,5,97.722,us,0,,PASS,Correct 6.0 divided by 3.0 reference
microbenchmark,primitive operations,Batched FPGA,DIV,230,230,5,88.974,us,0,,PASS,Maximum batch 46
stress_test,100000 operation run,Native AVR,ADD,100000,100000,1,104.725,us/op,,,PASS,One run; eight operand vectors
stress_test,100000 operation run,FPGA offload,ADD,100000,100000,1,104.285,us/op,,,PASS,Zero mismatches
stress_test,100000 operation run,Native AVR,SUB,100000,100000,1,105.383,us/op,,,PASS,One run; eight operand vectors
stress_test,100000 operation run,FPGA offload,SUB,100000,100000,1,104.285,us/op,,,PASS,Zero mismatches
stress_test,100000 operation run,Native AVR,MUL,100000,100000,1,118.869,us/op,,,PASS,One run; eight operand vectors
stress_test,100000 operation run,FPGA offload,MUL,100000,100000,1,104.285,us/op,,,PASS,Zero mismatches
stress_test,100000 operation run,Native AVR,DIV,100000,100000,1,239.219,us/op,,,PASS,One run; eight operand vectors
stress_test,100000 operation run,FPGA offload,DIV,100000,100000,1,101.781,us/op,,,PASS,Zero mismatches
randomized_scoreboard,100000 transactions,FPGA,bin1 normal operands,100000,100000,1,82621,count,,,PASS,Normal operands and operations
randomized_scoreboard,100000 transactions,FPGA,bin2 operand A unsupported,100000,100000,1,7143,count,,,PASS,Inf NaN subnormal or signed variants
randomized_scoreboard,100000 transactions,FPGA,bin3 operand B unsupported,100000,100000,1,7378,count,,,PASS,Inf NaN subnormal or signed variants
randomized_scoreboard,100000 transactions,FPGA,bin4 both operands unsupported,100000,100000,1,610,count,,,PASS,Combined special-value operands
randomized_scoreboard,100000 transactions,FPGA,bin5 division by zero,100000,100000,1,1848,count,,,PASS,Division operation with zero divisor
randomized_scoreboard,100000 transactions,FPGA,passed transactions,100000,100000,1,100000,count,,0,PASS,100000 passed 0 failed
newton_raphson_demo,sqrt2 Native AVR,Native AVR,all iterations,1,6,1,2560,us,0,,PASS,Six iterations
newton_raphson_demo,sqrt2 FPGA offload,Sequential FPGA,all iterations,1,6,1,19188,us,0,,PASS,Six iterations
newton_raphson_scaling,1 value,Native AVR,all operations,5,18,5,2664,us,0,,PASS,Median of five runs
newton_raphson_scaling,1 value,Sequential FPGA,all operations,5,18,5,1780,us,0,,PASS,Median of five runs
newton_raphson_scaling,1 value,Hybrid FPGA,all operations,5,18,5,1972,us,0,,PASS,Median of five runs
newton_raphson_scaling,1 value,Fully batched FPGA,all operations,5,18,5,2124,us,0,,PASS,Median of five runs
newton_raphson_scaling,2 values,Native AVR,all operations,5,36,5,5292,us,0,,PASS,Median of five runs
newton_raphson_scaling,2 values,Sequential FPGA,all operations,5,36,5,3536,us,0,,PASS,Median of five runs
newton_raphson_scaling,2 values,Hybrid FPGA,all operations,5,36,5,3728,us,0,,PASS,Median of five runs
newton_raphson_scaling,2 values,Fully batched FPGA,all operations,5,36,5,3876,us,0,,PASS,Median of five runs
newton_raphson_scaling,4 values,Native AVR,all operations,5,72,5,10656,us,0,,PASS,Median of five runs
newton_raphson_scaling,4 values,Sequential FPGA,all operations,5,72,5,7048,us,0,,PASS,Median of five runs
newton_raphson_scaling,4 values,Hybrid FPGA,all operations,5,72,5,7232,us,0,,PASS,Median of five runs
newton_raphson_scaling,4 values,Fully batched FPGA,all operations,5,72,5,7384,us,0,,PASS,Median of five runs
newton_raphson_scaling,8 values,Native AVR,all operations,5,144,5,21256,us,0,,PASS,Median of five runs
newton_raphson_scaling,8 values,Sequential FPGA,all operations,5,144,5,14072,us,0,,PASS,Median of five runs
newton_raphson_scaling,8 values,Hybrid FPGA,all operations,5,144,5,14248,us,0,,PASS,Median of five runs
newton_raphson_scaling,8 values,Fully batched FPGA,all operations,5,144,5,14400,us,0,,PASS,Median of five runs
newton_raphson_scaling,16 values,Native AVR,all operations,5,288,5,42504,us,0,,PASS,Median of five runs
newton_raphson_scaling,16 values,Sequential FPGA,all operations,5,288,5,28120,us,0,,PASS,Median of five runs
newton_raphson_scaling,16 values,Hybrid FPGA,all operations,5,288,5,28420,us,0,,PASS,Median of five runs
newton_raphson_scaling,16 values,Fully batched FPGA,all operations,5,288,5,28584,us,0,,PASS,Median of five runs
gauss_jordan_demo,2x2 Native AVR,Native AVR,all elimination steps,1,,1,1340,us,0,,PASS,Intermediate and final values
gauss_jordan_demo,2x2 FPGA offload,FPGA offload,all elimination steps,1,,1,928,us,0,,PASS,Intermediate and final values
gauss_jordan_scaling,2x2,Native AVR,all operations,5,9,5,984,us,0,,PASS,Median of five runs
gauss_jordan_scaling,2x2,Sequential FPGA,all operations,5,9,5,904,us,0,,PASS,Median of five runs
gauss_jordan_scaling,2x2,Hybrid FPGA,all operations,5,9,5,976,us,0,,PASS,Median of five runs
gauss_jordan_scaling,2x2,Fully batched FPGA,all operations,5,9,5,1124,us,0,,PASS,Median of five runs
gauss_jordan_scaling,3x3,Native AVR,all operations,5,30,5,3138,us,0,,PASS,Median of five runs
gauss_jordan_scaling,3x3,Sequential FPGA,all operations,5,30,5,1372,us,0,,PASS,Median of five runs
gauss_jordan_scaling,3x3,Hybrid FPGA,all operations,5,30,5,1372,us,0,,PASS,Median of five runs
gauss_jordan_scaling,3x3,Fully batched FPGA,all operations,5,30,5,1484,us,0,,PASS,Median of five runs
gauss_jordan_scaling,4x4,Native AVR,all operations,5,70,5,7480,us,0,,PASS,Median of five runs
gauss_jordan_scaling,4x4,Sequential FPGA,all operations,5,70,5,6908,us,0,,PASS,Median of five runs
gauss_jordan_scaling,4x4,Hybrid FPGA,all operations,5,70,5,7280,us,0,,PASS,Median of five runs
gauss_jordan_scaling,4x4,Fully batched FPGA,all operations,5,70,5,7760,us,0,,PASS,Median of five runs
gauss_jordan_scaling,6x6,Native AVR,all operations,5,231,5,24812,us,0,,PASS,Median of five runs
gauss_jordan_scaling,6x6,Sequential FPGA,all operations,5,231,5,22742,us,0,,PASS,Median of five runs
gauss_jordan_scaling,6x6,Hybrid FPGA,all operations,5,231,5,23652,us,0,,PASS,Median of five runs
gauss_jordan_scaling,6x6,Fully batched FPGA,all operations,5,231,5,23632,us,0,,PASS,Median of five runs
gauss_jordan_scaling,8x8,Native AVR,all operations,5,540,5,56572,us,0,,PASS,Median of five runs
gauss_jordan_scaling,8x8,Sequential FPGA,all operations,5,540,5,53048,us,0,,PASS,Median of five runs
gauss_jordan_scaling,8x8,Hybrid FPGA,all operations,5,540,5,53048,us,0,,PASS,Median of five runs
gauss_jordan_scaling,8x8,Fully batched FPGA,all operations,5,540,5,54796,us,0,,PASS,Median of five runs
gauss_jordan_scaling,10x10,Native AVR,all operations,5,1045,5,107868,us,0,,PASS,Median of five runs
gauss_jordan_scaling,10x10,Sequential FPGA,all operations,5,1045,5,102572,us,0,,PASS,Median of five runs
gauss_jordan_scaling,10x10,Hybrid FPGA,all operations,5,1045,5,105412,us,0,,PASS,Median of five runs
gauss_jordan_scaling,10x10,Fully batched FPGA,all operations,5,1045,5,112908,us,0,,PASS,Median of five runs
kalman_filter,1 filter,Native AVR,final state,5,1472,5,165832,us,632,,INFORMATIONAL,Native differs from IEEE Python reference
kalman_filter,1 filter,Sequential FPGA,final state,5,1472,5,145520,us,0,,PASS,FPGA exact against Python reference
kalman_filter,1 filter,Hybrid FPGA,final state,5,1472,5,144292,us,0,,PASS,FPGA exact against Python reference
kalman_filter,1 filter,Fully batched FPGA,final state,5,1472,5,179020,us,0,,PASS,FPGA exact against Python reference
kalman_filter,2 filters,Native AVR,final state,5,2944,5,312660,us,632,,INFORMATIONAL,Native differs from IEEE Python reference
kalman_filter,2 filters,Sequential FPGA,final state,5,2944,5,290960,us,0,,PASS,FPGA exact against Python reference
kalman_filter,2 filters,Hybrid FPGA,final state,5,2944,5,288496,us,0,,PASS,FPGA exact against Python reference
kalman_filter,2 filters,Fully batched FPGA,final state,5,2944,5,346600,us,0,,PASS,FPGA exact against Python reference
kalman_filter,4 filters,Native AVR,final state,5,5888,5,663248,us,632,,INFORMATIONAL,Native differs from IEEE Python reference
kalman_filter,4 filters,Sequential FPGA,final state,5,5888,5,581848,us,0,,PASS,FPGA exact against Python reference
kalman_filter,4 filters,Hybrid FPGA,final state,5,5888,5,576904,us,0,,PASS,FPGA exact against Python reference
kalman_filter,4 filters,Fully batched FPGA,final state,5,5888,5,681744,us,0,,PASS,FPGA exact against Python reference
kalman_filter,SRAM state,Atmega328P,minimum free SRAM,1,,,826,bytes,,,PASS,Minimum free SRAM during benchmark
```
