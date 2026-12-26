#pragma once

namespace sms::application {

int run(int argc, char** argv, int (*guest_main)());

const char* build_id();

}
