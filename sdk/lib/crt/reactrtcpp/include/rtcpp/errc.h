/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     std::errc, shared by <charconv> and <system_error>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>

namespace std
{
    /* Values match the C runtime's errno.h */
    enum class errc
    {
        address_family_not_supported = 102,
        address_in_use = 100,
        address_not_available = 101,
        already_connected = 113,
        argument_list_too_long = 7,
        argument_out_of_domain = 33,
        bad_address = 14,
        bad_file_descriptor = 9,
        bad_message = 104,
        broken_pipe = 32,
        connection_aborted = 106,
        connection_already_in_progress = 103,
        connection_refused = 107,
        connection_reset = 108,
        cross_device_link = 18,
        destination_address_required = 109,
        device_or_resource_busy = 16,
        directory_not_empty = 41,
        executable_format_error = 8,
        file_exists = 17,
        file_too_large = 27,
        filename_too_long = 38,
        function_not_supported = 40,
        host_unreachable = 110,
        identifier_removed = 111,
        illegal_byte_sequence = 42,
        inappropriate_io_control_operation = 25,
        interrupted = 4,
        invalid_argument = 22,
        invalid_seek = 29,
        io_error = 5,
        is_a_directory = 21,
        message_size = 115,
        network_down = 116,
        network_reset = 117,
        network_unreachable = 118,
        no_buffer_space = 119,
        no_child_process = 10,
        no_link = 121,
        no_lock_available = 39,
        no_message_available = 120,
        no_message = 122,
        no_protocol_option = 123,
        no_space_on_device = 28,
        no_stream_resources = 124,
        no_such_device_or_address = 6,
        no_such_device = 19,
        no_such_file_or_directory = 2,
        no_such_process = 3,
        not_a_directory = 20,
        not_a_socket = 128,
        not_a_stream = 125,
        not_connected = 126,
        not_enough_memory = 12,
        not_supported = 129,
        operation_canceled = 105,
        operation_in_progress = 112,
        operation_not_permitted = 1,
        operation_not_supported = 130,
        operation_would_block = 140,
        owner_dead = 133,
        permission_denied = 13,
        protocol_error = 134,
        protocol_not_supported = 135,
        read_only_file_system = 30,
        resource_deadlock_would_occur = 36,
        resource_unavailable_try_again = 11,
        result_out_of_range = 34,
        state_not_recoverable = 127,
        stream_timeout = 137,
        text_file_busy = 139,
        timed_out = 138,
        too_many_files_open_in_system = 23,
        too_many_files_open = 24,
        too_many_links = 31,
        too_many_symbolic_link_levels = 114,
        value_too_large = 132,
        wrong_protocol_type = 136
    };
}
