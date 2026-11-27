import os
import unittest

from . import session


class Test_Data_Object_Versioning(session.make_sessions_mixin([('otherrods', 'rods')], [('alice', 'apass')]), unittest.TestCase):

    def setUp(self):
        super(Test_Data_Object_Versioning, self).setUp()
        self.admin = self.admin_sessions[0]
        self.user = self.user_sessions[0]
        self.admin.assert_icommand('iadmin set_grid_configuration data_objects versioning_enabled 1')

    def tearDown(self):
        self.admin.assert_icommand('iadmin set_grid_configuration data_objects versioning_enabled 0')
        super(Test_Data_Object_Versioning, self).tearDown()

    def _replicas(self, logical_path):
        coll, name = os.path.split(logical_path)
        query = "select DATA_REPL_NUM, DATA_VERSION, DATA_REPL_STATUS where COLL_NAME = '%s' and DATA_NAME = '%s'" % (coll, name)
        out, _, _ = self.user.run_icommand(['iquest', '%s,%s,%s', query])
        return sorted(tuple(line.split(',')) for line in out.strip().splitlines())

    def test_write_creates_stale_previous_version(self):
        logical_path = os.path.join(self.user.session_collection, 'versioned')
        self.user.assert_icommand(['istream', 'write', logical_path], input='first')
        self.user.assert_icommand(['istream', 'write', logical_path], input='second')

        replicas = self._replicas(logical_path)
        self.assertEqual(2, len(replicas), msg=replicas)
        versions = {r[1] for r in replicas}
        self.assertEqual(2, len(versions), msg=replicas)

        self.user.assert_icommand(['iget', logical_path, '-'], 'STDOUT', 'second')

    def test_historical_version_is_read_only(self):
        logical_path = os.path.join(self.user.session_collection, 'readonly')
        self.user.assert_icommand(['istream', 'write', logical_path], input='first')
        self.user.assert_icommand(['istream', 'write', logical_path], input='second')

        stale = [r for r in self._replicas(logical_path) if r[2] == '0'][0]
        self.user.assert_icommand(
            ['istream', 'write', '-n', stale[0], logical_path], 'STDERR', 'HISTORICAL_VERSION_READ_ONLY', input='x')

    def test_historical_version_can_be_trimmed(self):
        logical_path = os.path.join(self.user.session_collection, 'trimmed')
        self.user.assert_icommand(['istream', 'write', logical_path], input='first')
        self.user.assert_icommand(['istream', 'write', logical_path], input='second')

        stale = [r for r in self._replicas(logical_path) if r[2] == '0'][0]
        self.user.assert_icommand(['itrim', '-N1', '-n', stale[0], logical_path], 'STDOUT', 'trimmed')
        self.assertEqual(1, len(self._replicas(logical_path)))

    def test_no_versions_when_disabled(self):
        self.admin.assert_icommand('iadmin set_grid_configuration data_objects versioning_enabled 0')
        logical_path = os.path.join(self.user.session_collection, 'unversioned')
        self.user.assert_icommand(['istream', 'write', logical_path], input='first')
        self.user.assert_icommand(['istream', 'write', logical_path], input='second')
        self.assertEqual(1, len(self._replicas(logical_path)))
