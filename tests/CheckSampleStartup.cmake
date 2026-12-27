# Exercise the application's actual argv handling, including Qt's built-in options.
file(MAKE_DIRECTORY "${CASE_ROOT}/data/samples/Graphite/spectroscopy/results")
set(sample "${CASE_ROOT}/data/samples/Graphite.sample.json")
set(workspace "${CASE_ROOT}/data/Experiment.workspace.json")
file(WRITE "${sample}" [=[
{"schema":"xri.sample","version":1,"id":"s1","name":"Graphite","show_comparison":true,"browse_samples":true}
]=])
file(WRITE "${workspace}" [=[
{"schema":"xri.workspace.session","version":2,"root":".","samples":[{"id":"s1","path":"samples/Graphite.sample.json"}],
 "active_sample_id":"s1","show_comparison":true,"browse_samples":true}
]=])
file(WRITE "${CASE_ROOT}/data/samples/Graphite/spectroscopy/results/spectrum_data.txt"
    "Energy(eV)\tIntensity\n270\t1\n280\t2\n290\t4\n300\t3\n")
function(check_browser mode)
    execute_process(COMMAND "${APP}" --smoke-test "${CASE_ROOT}/${mode}" ${ARGN}
        RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 20)
    if(NOT code EQUAL 0 OR NOT output MATCHES "Indexed spectra: 1[\r\n]" OR
       NOT EXISTS "${CASE_ROOT}/${mode}/window.png")
        message(FATAL_ERROR "Could not browse sample data in ${mode} (${code})\n${output}\n${error}")
    endif()
endfunction()
check_browser(standalone "${sample}")
check_browser(manifest --session "${workspace}")
check_browser(relaunch --language en --compare --xri-session "${workspace}")
check_browser(folder --compare "${CASE_ROOT}/data")
set(project "${CASE_ROOT}/active/Experiment.xri")
file(MAKE_DIRECTORY "${CASE_ROOT}/active/Experiment.data/samples/Graphite/spectroscopy/results")
file(WRITE "${project}" [=[
{"schema":"xri.project","version":1,"id":"p","name":"Experiment",
 "workspace":{"directory":"Experiment.data","active_sample_id":"s1","active_module":"comparison"},
 "samples":[{"id":"s1","name":"Graphite","folder":"Graphite"}],
 "show_comparison":true,"browse_samples":true,"log":[]}
]=])
file(WRITE "${CASE_ROOT}/active/Experiment.data/samples/Graphite/spectroscopy/results/spectrum_data.txt"
    "Energy(eV)\tIntensity\n270\t1\n280\t2\n290\t4\n300\t3\n")
check_browser(project --project "${project}")
check_browser(double_click "${project}")
check_browser(project_en --language en --compare --xri-session "${project}")
