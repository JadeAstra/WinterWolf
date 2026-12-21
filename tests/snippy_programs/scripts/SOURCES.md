# Where these programs came from

The programs (`*.py`) are not kept in the repository: `tools/tests/fetch.ww` downloads each into
`tests/remote/snippy_scripts` from the fixed commit below (checked against its SHA-256 in `tools/tests/sources.json`; seven that have
`\r\n` line ends there are kept with `\n`, as their `.out` files were made from). Their `.out` and
`.err` files, what CPython gives, are kept here. A program added gets a line in `sources.json`
(`.gitignore` keeps all of `tests/remote` out of the repository).

Part 5.5 of the Snippy plan (plans/snippy-plan.html): real scripts, unchanged, each checked against
what CPython 3.14 gives (tools/snippy/expect.sh). Picked 2026-11-26 from those that import only
modules Snippy has, take no input and read no files, by topic, at random with a fixed seed
(40 to 200 lines each). A second 60 added 2026-11-29 the same way, and a third the same day
(another seed, 58 kept: two left out, one reading a data file, one printing its own path).

Where ww differs by design: `maths_numerical_analysis_newton_raphson.py` follows Newton's method on
tanh(x)^2 - e^3x by finite differences, which carries a last-bit difference in tanh or exp through
every later step. ww's own functions (plans/outstanding.html, o-own-maths) give the nearest float
there, glibc's under CPython not always: its `.ww.out` is what ww gives, the same as running the
program's steps with exp and tanh correctly rounded in decimal (2026-12-09), and is what is checked.

- From TheAlgorithms/Python (https://github.com/TheAlgorithms/Python), commit 30507bbe41397065728167fb09aa820f9fce8dc7 2026-11-11,
  under the MIT licence (tests/remote/LICENSE-TheAlgorithms.md, once fetched). Each named after its path there, "/" made "_".
- demo_*.py: from CPython's Tools/demo (https://github.com/python/cpython, branch 3.11, commit
  070a348bc88659485374e934ad07fee40d625589 2026-11-16), under the Python Software Foundation licence (tests/remote/LICENSE-Python.txt, once fetched).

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
both times. Unchanged, under the MIT licence (tests/remote/LICENSE-TheAlgorithms.md, once fetched).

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
| project_euler_problem_138.py | TheAlgorithms/Python project_euler/problem_138/sol1.py |
| conversions_octal_to_hexadecimal.py | TheAlgorithms/Python conversions/octal_to_hexadecimal.py |
| data_structures_heap_max_heap.py | TheAlgorithms/Python data_structures/heap/max_heap.py |
| graphs_depth_first_search_2.py | TheAlgorithms/Python graphs/depth_first_search_2.py |
| physics_newtons_second_law_of_motion.py | TheAlgorithms/Python physics/newtons_second_law_of_motion.py |
| project_euler_problem_009.py | TheAlgorithms/Python project_euler/problem_009/sol1.py |
| strings_is_valid_email_address.py | TheAlgorithms/Python strings/is_valid_email_address.py |
| data_structures_binary_tree_inorder_tree_traversal_2022.py | TheAlgorithms/Python data_structures/binary_tree/inorder_tree_traversal_2022.py |
| project_euler_problem_043.py | TheAlgorithms/Python project_euler/problem_043/sol1.py |
| conversions_time_conversions.py | TheAlgorithms/Python conversions/time_conversions.py |
| dynamic_programming_knapsack.py | TheAlgorithms/Python dynamic_programming/knapsack.py |
| greedy_methods_smallest_range.py | TheAlgorithms/Python greedy_methods/smallest_range.py |
| maths_modular_division.py | TheAlgorithms/Python maths/modular_division.py |
| project_euler_problem_006.py | TheAlgorithms/Python project_euler/problem_006/sol1.py |
| sorts_topological_sort.py | TheAlgorithms/Python sorts/topological_sort.py |
| data_structures_binary_tree_binary_tree_maximum_path_sum.py | TheAlgorithms/Python data_structures/binary_tree/binary_tree_maximum_path_sum.py |
| dynamic_programming_bitmask.py | TheAlgorithms/Python dynamic_programming/bitmask.py |
| project_euler_problem_095.py | TheAlgorithms/Python project_euler/problem_095/sol1.py |
| sorts_pigeonhole_sort.py | TheAlgorithms/Python sorts/pigeonhole_sort.py |
| strings_credit_card_validator.py | TheAlgorithms/Python strings/credit_card_validator.py |
| backtracking_n_queens_math.py | TheAlgorithms/Python backtracking/n_queens_math.py |
| bit_manipulation_index_of_rightmost_set_bit.py | TheAlgorithms/Python bit_manipulation/index_of_rightmost_set_bit.py |
| project_euler_problem_002.py | TheAlgorithms/Python project_euler/problem_002/sol1.py |
| backtracking_generate_parentheses_iterative.py | TheAlgorithms/Python backtracking/generate_parentheses_iterative.py |
| ciphers_vernam_cipher.py | TheAlgorithms/Python ciphers/vernam_cipher.py |
| financial_simple_moving_average.py | TheAlgorithms/Python financial/simple_moving_average.py |
| project_euler_problem_113.py | TheAlgorithms/Python project_euler/problem_113/sol1.py |
| sorts_tree_sort.py | TheAlgorithms/Python sorts/tree_sort.py |
| strings_rabin_karp.py | TheAlgorithms/Python strings/rabin_karp.py |
| backtracking_all_subsequences.py | TheAlgorithms/Python backtracking/all_subsequences.py |
| graphs_dijkstra.py | TheAlgorithms/Python graphs/dijkstra.py |
| matrix_max_area_of_island.py | TheAlgorithms/Python matrix/max_area_of_island.py |
| project_euler_problem_028.py | TheAlgorithms/Python project_euler/problem_028/sol1.py |
| strings_edit_distance.py | TheAlgorithms/Python strings/edit_distance.py |
| dynamic_programming_floyd_warshall.py | TheAlgorithms/Python dynamic_programming/floyd_warshall.py |
| graphs_breadth_first_search_shortest_path_2.py | TheAlgorithms/Python graphs/breadth_first_search_shortest_path_2.py |
| maths_polynomial_evaluation.py | TheAlgorithms/Python maths/polynomial_evaluation.py |
| project_euler_problem_030.py | TheAlgorithms/Python project_euler/problem_030/sol1.py |
| ciphers_beaufort_cipher.py | TheAlgorithms/Python ciphers/beaufort_cipher.py |
| project_euler_problem_051.py | TheAlgorithms/Python project_euler/problem_051/sol1.py |
| strings_jaro_winkler.py | TheAlgorithms/Python strings/jaro_winkler.py |
| project_euler_problem_004.py | TheAlgorithms/Python project_euler/problem_004/sol1.py |
| sorts_odd_even_transposition_single_threaded.py | TheAlgorithms/Python sorts/odd_even_transposition_single_threaded.py |
| project_euler_problem_075.py | TheAlgorithms/Python project_euler/problem_075/sol1.py |
| bit_manipulation_swap_all_odd_and_even_bits.py | TheAlgorithms/Python bit_manipulation/swap_all_odd_and_even_bits.py |
| data_structures_binary_tree_persistent_segment_tree.py | TheAlgorithms/Python data_structures/binary_tree/persistent_segment_tree.py |
| graphs_greedy_min_vertex_cover.py | TheAlgorithms/Python graphs/greedy_min_vertex_cover.py |
| physics_hubble_parameter.py | TheAlgorithms/Python physics/hubble_parameter.py |
| project_euler_problem_174.py | TheAlgorithms/Python project_euler/problem_174/sol1.py |
| sorts_tim_sort.py | TheAlgorithms/Python sorts/tim_sort.py |
| strings_wildcard_pattern_matching.py | TheAlgorithms/Python strings/wildcard_pattern_matching.py |
| ciphers_permutation_cipher.py | TheAlgorithms/Python ciphers/permutation_cipher.py |
| dynamic_programming_narcissistic_number.py | TheAlgorithms/Python dynamic_programming/narcissistic_number.py |
| graphs_dijkstra_alternate.py | TheAlgorithms/Python graphs/dijkstra_alternate.py |
| maths_find_min.py | TheAlgorithms/Python maths/find_min.py |
| project_euler_problem_037.py | TheAlgorithms/Python project_euler/problem_037/sol1.py |
| data_structures_linked_list_reverse_k_group.py | TheAlgorithms/Python data_structures/linked_list/reverse_k_group.py |
| dynamic_programming_combination_sum_iv.py | TheAlgorithms/Python dynamic_programming/combination_sum_iv.py |
