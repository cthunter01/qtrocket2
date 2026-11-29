# The tests of the GUI area binding (gui/src/binding): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    appearance_editing_golden_tests.cpp
    AppearanceEditingTests.cpp
    BindingTestSupport.cpp
    BoolBindingTests.cpp
    ColorBindingTests.cpp
    ComponentSelectionTests.cpp
    DoubleBindingTests.cpp
    EnumBindingTests.cpp
    IntBindingTests.cpp
    MaterialBindingTests.cpp
    multi_edit_tests.cpp
    ObjectSelectionTests.cpp
    PresetBindingTests.cpp
    PresetDiameterFiltersTests.cpp
    PropertySourceTests.cpp
    SliderMappingTests.cpp
    StringBindingTests.cpp
    TransitionShapeBindingTests.cpp
)
