# Where these programs came from

Part 5.5 of the Snippy plan (docs/snippy-plan.html): real scripts, unchanged, each checked against
what CPython 3.14 gives (tools/snippy/expect.sh). Picked 2026-11-26 from those that import only
modules Snippy has, take no input and read no files, by topic, at random with a fixed seed
(40 to 200 lines each).

- From TheAlgorithms/Python (https://github.com/TheAlgorithms/Python), commit 30507bbe41397065728167fb09aa820f9fce8dc7 2026-11-11,
  under the MIT licence: LICENSE-TheAlgorithms.md. Each named after its path there, "/" made "_".
- demo_*.py: from CPython's Tools/demo (https://github.com/python/cpython, branch 3.11, commit
  070a348bc88659485374e934ad07fee40d625589 2026-11-16), under the Python Software Foundation licence: LICENSE-Python.txt.

| Program | From |
|---|---|
| maths_digital_root.py | TheAlgorithms/Python maths/digital_root.py |
| maths_series_logarithmic_series.py | TheAlgorithms/Python maths/series/logarithmic_series.py |
| maths_series_alternate_harmonic_series.py | TheAlgorithms/Python maths/series/alternate_harmonic_series.py |
| maths_numerical_analysis_newton_raphson.py | TheAlgorithms/Python maths/numerical_analysis/newton_raphson.py |
| project_euler_problem_587.py | TheAlgorithms/Python project_euler/problem_587/sol1.py |
| project_euler_problem_033.py | TheAlgorithms/Python project_euler/problem_033/sol1.py |
| project_euler_problem_019.py | TheAlgorithms/Python project_euler/problem_019/sol1.py |
| project_euler_problem_010.py | TheAlgorithms/Python project_euler/problem_010/sol1.py |
| data_structures_stacks_stack_with_doubly_linked_list.py | TheAlgorithms/Python data_structures/stacks/stack_with_doubly_linked_list.py |
| data_structures_trie_trie.py | TheAlgorithms/Python data_structures/trie/trie.py |
| data_structures_binary_tree_flatten_binarytree_to_linkedlist.py | TheAlgorithms/Python data_structures/binary_tree/flatten_binarytree_to_linkedlist.py |
| data_structures_arrays_permutations.py | TheAlgorithms/Python data_structures/arrays/permutations.py |
| data_structures_arrays_reverse_array.py | TheAlgorithms/Python data_structures/arrays/reverse_array.py |
| strings_split.py | TheAlgorithms/Python strings/split.py |
| strings_string_switch_case.py | TheAlgorithms/Python strings/string_switch_case.py |
| strings_is_isomorphic.py | TheAlgorithms/Python strings/is_isomorphic.py |
| strings_text_justification.py | TheAlgorithms/Python strings/text_justification.py |
| dynamic_programming_matrix_chain_order.py | TheAlgorithms/Python dynamic_programming/matrix_chain_order.py |
| dynamic_programming_fizz_buzz.py | TheAlgorithms/Python dynamic_programming/fizz_buzz.py |
| dynamic_programming_wildcard_matching.py | TheAlgorithms/Python dynamic_programming/wildcard_matching.py |
| dynamic_programming_longest_common_subsequence.py | TheAlgorithms/Python dynamic_programming/longest_common_subsequence.py |
| conversions_octal_to_binary.py | TheAlgorithms/Python conversions/octal_to_binary.py |
| conversions_decimal_to_any.py | TheAlgorithms/Python conversions/decimal_to_any.py |
| graphs_a_star.py | TheAlgorithms/Python graphs/a_star.py |
| graphs_breadth_first_search_shortest_path.py | TheAlgorithms/Python graphs/breadth_first_search_shortest_path.py |
| graphs_eulerian_path_and_circuit_for_undirected_graph.py | TheAlgorithms/Python graphs/eulerian_path_and_circuit_for_undirected_graph.py |
| bit_manipulation_binary_and_operator.py | TheAlgorithms/Python bit_manipulation/binary_and_operator.py |
| bit_manipulation_power_of_4.py | TheAlgorithms/Python bit_manipulation/power_of_4.py |
| physics_center_of_mass.py | TheAlgorithms/Python physics/center_of_mass.py |
| physics_bragg_angle.py | TheAlgorithms/Python physics/bragg_angle.py |
| ciphers_playfair_cipher.py | TheAlgorithms/Python ciphers/playfair_cipher.py |
| ciphers_morse_code.py | TheAlgorithms/Python ciphers/morse_code.py |
| ciphers_columnar_transposition.py | TheAlgorithms/Python ciphers/columnar_transposition.py |
| electronics_half_wave_rectifier.py | TheAlgorithms/Python electronics/half_wave_rectifier.py |
| sorts_recursive_quick_sort.py | TheAlgorithms/Python sorts/recursive_quick_sort.py |
| sorts_slowsort.py | TheAlgorithms/Python sorts/slowsort.py |
| sorts_bubble_sort_recursive.py | TheAlgorithms/Python sorts/bubble_sort_recursive.py |
| other_magicdiamondpattern.py | TheAlgorithms/Python other/magicdiamondpattern.py |
| other_greedy.py | TheAlgorithms/Python other/greedy.py |
| financial_value_at_risk.py | TheAlgorithms/Python financial/value_at_risk.py |
| backtracking_power_sum.py | TheAlgorithms/Python backtracking/power_sum.py |
| backtracking_sum_of_subsets.py | TheAlgorithms/Python backtracking/sum_of_subsets.py |
| matrix_spiral_print.py | TheAlgorithms/Python matrix/spiral_print.py |
| boolean_algebra_imply_gate.py | TheAlgorithms/Python boolean_algebra/imply_gate.py |
| divide_and_conquer_power.py | TheAlgorithms/Python divide_and_conquer/power.py |
| greedy_methods_gas_station.py | TheAlgorithms/Python greedy_methods/gas_station.py |
| geometry_jarvis_march.py | TheAlgorithms/Python geometry/jarvis_march.py |
| scheduling_job_sequencing_with_deadline.py | TheAlgorithms/Python scheduling/job_sequencing_with_deadline.py |
| hashes_luhn.py | TheAlgorithms/Python hashes/luhn.py |
| maths_special_numbers_bell_numbers.py | TheAlgorithms/Python maths/special_numbers/bell_numbers.py |
| maths_numerical_analysis_nth_root.py | TheAlgorithms/Python maths/numerical_analysis/nth_root.py |
| project_euler_problem_040.py | TheAlgorithms/Python project_euler/problem_040/sol1.py |
| demo_beer.py | cpython Tools/demo/beer.py |
| demo_queens.py | cpython Tools/demo/queens.py |
| demo_vector.py | cpython Tools/demo/vector.py |

## The second batch (2026-11-29)

60 more from TheAlgorithms/Python at the same commit (30507bbe41397065728167fb09aa820f9fce8dc7), picked
the same way among the 577 that now qualify (Snippy had gained timeit, heapq, pprint, hashlib,
unittest, argparse, difflib, decimal, traceback and contextlib): only modules Snippy has, no input(),
no files, 40 to 200 lines, a `__main__` part; by topic (the top folder) in turn, at random with the
seed 20261129; each run twice by CPython 3.14 and kept where it ended with 0 and printed the same
both times. Unchanged, under the MIT licence (LICENSE-TheAlgorithms.md).

| Program | From |
|---|---|
| boolean_algebra_nor_gate.py | TheAlgorithms/Python boolean_algebra/nor_gate.py |
| data_compression_run_length_encoding.py | TheAlgorithms/Python data_compression/run_length_encoding.py |
| data_structures_binary_tree_merge_two_binary_trees.py | TheAlgorithms/Python data_structures/binary_tree/merge_two_binary_trees.py |
| dynamic_programming_smith_waterman.py | TheAlgorithms/Python dynamic_programming/smith_waterman.py |
| fractals_sierpinski_carpet.py | TheAlgorithms/Python fractals/sierpinski_carpet.py |
| graphics_vector3_for_2d_rendering.py | TheAlgorithms/Python graphics/vector3_for_2d_rendering.py |
| hashes_crc32.py | TheAlgorithms/Python hashes/crc32.py |
| machine_learning_apriori_algorithm.py | TheAlgorithms/Python machine_learning/apriori_algorithm.py |
| project_euler_problem_074.py | TheAlgorithms/Python project_euler/problem_074/sol1.py |
| quantum_shor_algorithm.py | TheAlgorithms/Python quantum/shor_algorithm.py |
| scheduling_non_preemptive_shortest_job_first.py | TheAlgorithms/Python scheduling/non_preemptive_shortest_job_first.py |
| blockchain_simple_proof_of_work.py | TheAlgorithms/Python blockchain/simple_proof_of_work.py |
| cellular_automata_elementary_cellular_automaton.py | TheAlgorithms/Python cellular_automata/elementary_cellular_automaton.py |
| data_compression_coordinate_compression.py | TheAlgorithms/Python data_compression/coordinate_compression.py |
| data_structures_stacks_postfix_to_infix_conversion.py | TheAlgorithms/Python data_structures/stacks/postfix_to_infix_conversion.py |
| financial_exponential_moving_average.py | TheAlgorithms/Python financial/exponential_moving_average.py |
| greedy_methods_fractional_cover_problem.py | TheAlgorithms/Python greedy_methods/fractional_cover_problem.py |
| machine_learning_dbscan.py | TheAlgorithms/Python machine_learning/dbscan.py |
| maths_pi_generator.py | TheAlgorithms/Python maths/pi_generator.py |
| matrix_largest_square_area_in_matrix.py | TheAlgorithms/Python matrix/largest_square_area_in_matrix.py |
| project_euler_problem_180.py | TheAlgorithms/Python project_euler/problem_180/sol1.py |
| scheduling_first_come_first_served.py | TheAlgorithms/Python scheduling/first_come_first_served.py |
| ciphers_fractionated_morse_cipher.py | TheAlgorithms/Python ciphers/fractionated_morse_cipher.py |
| financial_sharpe_ratio.py | TheAlgorithms/Python financial/sharpe_ratio.py |
| graphs_check_bipatrite.py | TheAlgorithms/Python graphs/check_bipatrite.py |
| machine_learning_self_organizing_map.py | TheAlgorithms/Python machine_learning/self_organizing_map.py |
| networking_flow_ford_fulkerson.py | TheAlgorithms/Python networking_flow/ford_fulkerson.py |
| physics_kinetic_energy.py | TheAlgorithms/Python physics/kinetic_energy.py |
| project_euler_problem_085.py | TheAlgorithms/Python project_euler/problem_085/sol1.py |
| scheduling_round_robin.py | TheAlgorithms/Python scheduling/round_robin.py |
| boolean_algebra_karnaugh_map_simplification.py | TheAlgorithms/Python boolean_algebra/karnaugh_map_simplification.py |
| data_structures_binary_tree_diameter_of_binary_tree.py | TheAlgorithms/Python data_structures/binary_tree/diameter_of_binary_tree.py |
| graphs_g_topological_sort.py | TheAlgorithms/Python graphs/g_topological_sort.py |
| machine_learning_rmsprop.py | TheAlgorithms/Python machine_learning/rmsprop.py |
| maths_shoelace_area.py | TheAlgorithms/Python maths/shoelace_area.py |
| networking_flow_minimum_cut.py | TheAlgorithms/Python networking_flow/minimum_cut.py |
| other_gauss_easter.py | TheAlgorithms/Python other/gauss_easter.py |
| project_euler_problem_686.py | TheAlgorithms/Python project_euler/problem_686/sol1.py |
| scheduling_job_sequence_with_deadline.py | TheAlgorithms/Python scheduling/job_sequence_with_deadline.py |
| backtracking_sudoku.py | TheAlgorithms/Python backtracking/sudoku.py |
| divide_and_conquer_inversions.py | TheAlgorithms/Python divide_and_conquer/inversions.py |
| maths_chudnovsky_algorithm.py | TheAlgorithms/Python maths/chudnovsky_algorithm.py |
| matrix_rotate_matrix.py | TheAlgorithms/Python matrix/rotate_matrix.py |
| other_activity_selection.py | TheAlgorithms/Python other/activity_selection.py |
| project_euler_problem_065.py | TheAlgorithms/Python project_euler/problem_065/sol1.py |
| strings_autocomplete_using_trie.py | TheAlgorithms/Python strings/autocomplete_using_trie.py |
| backtracking_crossword_puzzle_solver.py | TheAlgorithms/Python backtracking/crossword_puzzle_solver.py |
| data_structures_linked_list_merge_two_lists.py | TheAlgorithms/Python data_structures/linked_list/merge_two_lists.py |
| greedy_methods_best_time_to_buy_and_sell_stock.py | TheAlgorithms/Python greedy_methods/best_time_to_buy_and_sell_stock.py |
| project_euler_problem_053.py | TheAlgorithms/Python project_euler/problem_053/sol1.py |
| sorts_flash_sort.py | TheAlgorithms/Python sorts/flash_sort.py |
| strings_naive_string_search.py | TheAlgorithms/Python strings/naive_string_search.py |
| backtracking_minimax.py | TheAlgorithms/Python backtracking/minimax.py |
| ciphers_mixed_keyword_cypher.py | TheAlgorithms/Python ciphers/mixed_keyword_cypher.py |
| divide_and_conquer_closest_pair_of_points.py | TheAlgorithms/Python divide_and_conquer/closest_pair_of_points.py |
| dynamic_programming_trapped_water.py | TheAlgorithms/Python dynamic_programming/trapped_water.py |
| graphs_greedy_best_first.py | TheAlgorithms/Python graphs/greedy_best_first.py |
| maths_decimal_isolate.py | TheAlgorithms/Python maths/decimal_isolate.py |
| matrix_nth_fibonacci_using_matrix_exponentiation.py | TheAlgorithms/Python matrix/nth_fibonacci_using_matrix_exponentiation.py |
| project_euler_problem_117.py | TheAlgorithms/Python project_euler/problem_117/sol1.py |
