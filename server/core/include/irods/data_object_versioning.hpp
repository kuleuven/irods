#ifndef IRODS_DATA_OBJECT_VERSIONING_HPP
#define IRODS_DATA_OBJECT_VERSIONING_HPP

/// \file

#include <cstdint>
#include <string>
#include <string_view>

struct RsComm;
struct DataObjInfo;

/// Helpers for data object versioning.
///
/// A version of a data object is a set of replicas sharing the same data_id and the same R_DATA_MAIN.data_version
/// value. The current version is the one with the highest numeric data_version. Replicas of lower versions are
/// "historical": they are stale, and may only be read or deleted.
namespace irods::data_object_versioning
{
    /// Grid configuration namespace and option which enable versioning grid-wide.
    ///
    /// Enable with: iadmin set_grid_configuration data_objects versioning_enabled 1
    constexpr auto grid_configuration_namespace = std::string_view{"data_objects"};
    constexpr auto grid_configuration_option = std::string_view{"versioning_enabled"};

    /// Determines whether versioning is enabled for the grid.
    ///
    /// Any failure to determine the setting results in versioning being treated as disabled.
    ///
    /// \param[in] _comm Server connection.
    ///
    /// \return A boolean.
    auto is_enabled(RsComm& _comm) -> bool;

    /// Parses a data_version string into a number. Unset, empty, or non-numeric values are version 0.
    ///
    /// \param[in] _version The data_version string.
    ///
    /// \return The numeric version.
    auto parse_version(std::string_view _version) noexcept -> std::int64_t;

    /// Returns the highest version found in a list of replicas.
    ///
    /// \param[in] _replicas Head of a DataObjInfo list. May be null.
    ///
    /// \return The highest numeric version, or 0 if the list is empty.
    auto current_version(const DataObjInfo* _replicas) noexcept -> std::int64_t;

    /// Determines whether a replica belongs to a version older than the current one.
    ///
    /// \param[in] _replica   The replica to test.
    /// \param[in] _replicas  Head of the DataObjInfo list which contains _replica.
    ///
    /// \return A boolean.
    auto is_historical(const DataObjInfo& _replica, const DataObjInfo* _replicas) noexcept -> bool;

    /// Returns the version string for the version which follows the current one.
    ///
    /// \param[in] _replicas Head of a DataObjInfo list. May be null.
    ///
    /// \return The next version as a decimal string.
    auto next_version(const DataObjInfo* _replicas) -> std::string;
} // namespace irods::data_object_versioning

#endif // IRODS_DATA_OBJECT_VERSIONING_HPP
