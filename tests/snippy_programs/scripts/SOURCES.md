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
