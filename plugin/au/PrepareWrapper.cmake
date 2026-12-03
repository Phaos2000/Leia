# Generate a local experimental adapter from the pinned SDK. Never edit the SDK.
function(leia_replace_once variable needle replacement)
    string(FIND "${${variable}}" "${needle}" first)
    if(first LESS 0)
        message(FATAL_ERROR "Leia AU adapter: missing pinned SDK anchor: ${needle}")
    endif()
    string(LENGTH "${needle}" n)
    math(EXPR rest "${first}+${n}")
    string(SUBSTRING "${${variable}}" ${rest} -1 tail)
    string(FIND "${tail}" "${needle}" second)
    if(NOT second LESS 0)
        message(FATAL_ERROR "Leia AU adapter: ambiguous pinned SDK anchor: ${needle}")
    endif()
    string(REPLACE "${needle}" "${replacement}" result "${${variable}}")
    set(${variable} "${result}" PARENT_SCOPE)
endfunction()

function(leia_prepare_auv2 sdk output)
    file(READ "${sdk}/public.sdk/source/vst/auwrapper/auwrapper.mm" wrapper)
    string(REPLACE "\r\n" "\n" wrapper "${wrapper}")
    leia_replace_once(wrapper [=[#include "auwrapper.h"]=] [=[#include "auwrapper.h"
#include "MidiOutput.h"]=])
    leia_replace_once(wrapper [=[void addEvent (UInt8 status, UInt8 channel, UInt8 data1, UInt8 data2, UInt32 inStartFrame);]=]
        [=[void addEvent (UInt8 status, UInt8 channel, UInt8 data1, UInt8 data2, UInt32 inStartFrame, UInt8 byteCount = 3);]=])
    leia_replace_once(wrapper [=[UInt32 startFrame;
	};]=] [=[UInt32 startFrame;
        UInt8 byteCount;
	};]=])
    leia_replace_once(wrapper "mMIDIMessageList.reserve (16);" "mMIDIMessageList.reserve (128);")
    leia_replace_once(wrapper [=[UInt8 data2, UInt32 inStartFrame)
{
	MIDIMessageInfoStruct info = {status, channel, data1, data2, inStartFrame};]=]
        [=[UInt8 data2, UInt32 inStartFrame, UInt8 byteCount)
{
	MIDIMessageInfoStruct info = {status, channel, data1, data2, inStartFrame, byteCount};]=])
    leia_replace_once(wrapper [=[data.size (), data.data ());]=] [=[item.byteCount, data.data ());]=])
    string(FIND "${wrapper}" "inline void AUWrapper::processOutputEvents (" begin)
    if(begin LESS 0)
        message(FATAL_ERROR "Leia AU adapter: missing output dispatcher")
    endif()
    string(SUBSTRING "${wrapper}" ${begin} -1 tail)
    string(FIND "${tail}" "\n//--------------------------------------------------------------------------------------------\n#ifdef SMTG_AUWRAPPER_USES_AUSDK" end)
    if(end LESS 0)
        message(FATAL_ERROR "Leia AU adapter: missing output dispatcher boundary")
    endif()
    string(SUBSTRING "${wrapper}" 0 ${begin} prefix)
    string(SUBSTRING "${tail}" ${end} -1 suffix)
    set(dispatch [=[
inline void AUWrapper::processOutputEvents (const AudioTimeStamp& inTimeStamp)
{
    if (midiOutCount > 0 && mCallbackHelper)
    {
        const int32 total = outputEvents.getEventCount ();
        for (int32 i = 0; i < total; ++i)
        {
            Event event{};
            if (outputEvents.getEvent (i, event) != kResultOk)
                break;
            const auto m = leia::au::translate (event);
            if (m.size)
                mCallbackHelper->addEvent (m.bytes[0], m.bytes[0] & 15, m.bytes[1],
                                           m.bytes[2], m.offset, m.size);
        }
        mCallbackHelper->fireAtTimeStamp (inTimeStamp);
    }
    outputEvents.clear ();
}
]=])
    file(MAKE_DIRECTORY "${output}")
    file(WRITE "${output}/auwrapper.mm" "${prefix}${dispatch}${suffix}")

    # SDK's normal AU target writes into the user's Components directory and
    # creates a link to the build tree. Our experimental build must do neither.
    file(READ "${sdk}/cmake/modules/SMTG_AddVST3AuV2.cmake" rules)
    string(REPLACE "\r\n" "\n" rules "${rules}")
    string(REPLACE "smtg_target_add_auv2" "leia_target_add_auv2" rules "${rules}")
    leia_replace_once(rules [=[${public_sdk_SOURCE_DIR}/source/vst/auwrapper/auwrapper.mm]=]
        [=[${LEIA_PATCHED_AU_WRAPPER}]=])
    leia_replace_once(rules [=[        smtg_target_setup_universal_binary(${target})]=]
        [=[        target_include_directories(${target} PRIVATE "${public_sdk_SOURCE_DIR}/source/vst/auwrapper" "${LEIA_AU_SOURCE_DIR}")
        smtg_target_setup_universal_binary(${target})]=])
    string(FIND "${rules}" [=[        add_custom_command(TARGET ${target} POST_BUILD]=] begin)
    if(begin LESS 0)
        message(FATAL_ERROR "Leia AU adapter: missing SDK install block")
    endif()
    string(SUBSTRING "${rules}" ${begin} -1 tail)
    string(FIND "${tail}" "    endfunction(leia_target_add_auv2)" end)
    if(end LESS 0)
        message(FATAL_ERROR "Leia AU adapter: missing SDK install block boundary")
    endif()
    string(SUBSTRING "${rules}" 0 ${begin} prefix)
    string(SUBSTRING "${tail}" ${end} -1 suffix)
    set(package [=[
        # The Xcode project uses PRODUCT_NAME/WRAPPER_EXTENSION overrides.
        # CMake TARGET_BUNDLE_DIR resolves .bundle paths, not the actual
        # .vst3 and .component outputs. Use the pinned SDK's package paths.
        get_target_property(leia_vst3_package ${ARG_VST3_PLUGIN_TARGET} SMTG_PLUGIN_PACKAGE_PATH)
        if(NOT leia_vst3_package)
            message(FATAL_ERROR "Leia AU adapter: missing VST3 package path")
        endif()
        set(leia_au_package "${outputdir}/${ARG_BUNDLE_NAME}.component")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${leia_au_package}/Contents/Resources"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${leia_vst3_package}" "${leia_au_package}/Contents/Resources/plugin.vst3"
            COMMAND /usr/bin/codesign --force --sign - "${leia_au_package}"
            VERBATIM
        )

]=])
    file(WRITE "${output}/LeiaAddAuV2.cmake" "${prefix}${package}${suffix}")
endfunction()