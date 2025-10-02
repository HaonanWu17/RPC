#pragma once
#include "service.h"
#include "json_serializer.h"
#include <nlohmann/json.hpp>

namespace rpc {

class CalculatorService : public Service {
public:
    std::string GetServiceName() const override { return "CalculatorService"; }

    bool HandleRequest(const std::string& /*method_name*/,
                       const std::string& args,
                       std::string& result) override {
        nlohmann::json in;
        JSONSerializer::deserialize(args, in);

        double a = in["a"].get<double>();
        double b = in["b"].get<double>();
        const std::string method = in["method"].get<std::string>();

        nlohmann::json out;
        out["a"] = a;
        out["b"] = b;
        out["method"] = method;

        if (method == "Add") {
            out["result"] = a + b;
        } else if (method == "Sub") {
            out["result"] = a - b;
        } else if (method == "Mul") {
            out["result"] = a * b;
        } else if (method == "Div") {
            if (b == 0) {
                out["error"] = "Division by zero";
            } else {
                out["result"] = a / b;
            }
        } else {
            out["error"] = "Unknown method: " + method;
        }

        result = JSONSerializer::serialize(out);
        return true;
    }
};

} // namespace rpc