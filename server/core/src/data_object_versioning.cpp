#include "irods/data_object_versioning.hpp"

#include "irods/client_connection.hpp"
#include "irods/fully_qualified_username.hpp"
#include "irods/get_grid_configuration_value.h"
#include "irods/irods_at_scope_exit.hpp"
#include "irods/irods_configuration_keywords.hpp"
#include "irods/irods_error.hpp"
#include "irods/irods_logger.hpp"
#include "irods/miscServerFunct.hpp"
#include "irods/objInfo.h"
#include "irods/rodsConnect.h"
#include "irods/rs_get_grid_configuration_value.hpp"

#include <charconv>
#include <cstdlib>
#include <cstring>
#include <string>

namespace irods::data_object_versioning
{
    auto is_enabled(RsComm& _comm) -> bool
    {
        using log_server = irods::experimental::log::server;

        std::string ns{grid_configuration_namespace};
        std::string option{grid_configuration_option};

        gridConfigurationInp_t gcinp{};
        std::strncpy(gcinp.name_space, ns.c_str(), sizeof(gcinp.name_space) - 1);
        std::strncpy(gcinp.option_name, option.c_str(), sizeof(gcinp.option_name) - 1);

        gridConfigurationOut_t* gcout{};
        const auto free_gcout = irods::at_scope_exit{[&gcout] { std::free(gcout); }};

        std::string svc_role;
        if (const auto ret = get_catalog_service_role(svc_role); !ret.ok()) {
            log_server::error("{}: get_catalog_service_role failed [ec={}]", __func__, ret.code());
            return false;
        }

        int ec = 0;

        if (irods::KW_CFG_SERVICE_ROLE_PROVIDER == svc_role) {
            ec = rs_get_grid_configuration_value(&_comm, &gcinp, &gcout);
        }
        else {
            // Consumers must ask the catalog service provider for the setting.
            rodsServerHost_t* host{};
            if (ec = getAndConnRcatHost(&_comm, PRIMARY_RCAT, _comm.myEnv.rodsZone, &host); ec < 0) {
                log_server::warn("{}: could not connect to catalog provider [ec={}]", __func__, ec);
                return false;
            }

            try {
                auto admin = irods::experimental::fully_qualified_username{_comm.myEnv.rodsUserName, _comm.myEnv.rodsZone};
                auto conn = irods::experimental::client_connection{host->hostName->name, _comm.myEnv.rodsPort, admin};
                ec = rc_get_grid_configuration_value(static_cast<RcComm*>(conn), &gcinp, &gcout);
            }
            catch (...) {
                log_server::warn("{}: failed to query catalog provider", __func__);
                return false;
            }
        }

        // The option is not set on most grids, which is not an error.
        if (ec < 0 || nullptr == gcout) {
            return false;
        }

        return std::strncmp(gcout->option_value, "1", 2) == 0;
    } // is_enabled

    auto parse_version(std::string_view _version) noexcept -> std::int64_t
    {
        std::int64_t v{};
        const auto [ptr, ec] = std::from_chars(_version.data(), _version.data() + _version.size(), v);
        return (std::errc{} == ec && ptr == _version.data() + _version.size() && v > 0) ? v : 0;
    } // parse_version

    auto current_version(const DataObjInfo* _replicas) noexcept -> std::int64_t
    {
        std::int64_t current{};

        for (const auto* r = _replicas; r; r = r->next) {
            if (const auto v = parse_version(r->version); v > current) {
                current = v;
            }
        }

        return current;
    } // current_version

    auto is_historical(const DataObjInfo& _replica, const DataObjInfo* _replicas) noexcept -> bool
    {
        return parse_version(_replica.version) < current_version(_replicas);
    } // is_historical

    auto next_version(const DataObjInfo* _replicas) -> std::string
    {
        return std::to_string(current_version(_replicas) + 1);
    } // next_version
} // namespace irods::data_object_versioning
