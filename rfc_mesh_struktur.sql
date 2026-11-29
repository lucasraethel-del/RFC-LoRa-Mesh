/*M!999999\- enable the sandbox mode */ 
-- MariaDB dump 10.20-11.8.9-MariaDB, for debian-linux-gnu (aarch64)
--
-- Host: localhost    Database: rfc_mesh
-- ------------------------------------------------------
-- Server version	11.8.9-MariaDB-0+deb13u1 from Debian

/*!40101 SET @OLD_CHARACTER_SET_CLIENT=@@CHARACTER_SET_CLIENT */;
/*!40101 SET @OLD_CHARACTER_SET_RESULTS=@@CHARACTER_SET_RESULTS */;
/*!40101 SET @OLD_COLLATION_CONNECTION=@@COLLATION_CONNECTION */;
/*!40101 SET NAMES utf8mb4 */;
/*!40103 SET @OLD_TIME_ZONE=@@TIME_ZONE */;
/*!40103 SET TIME_ZONE='+00:00' */;
/*!40014 SET @OLD_UNIQUE_CHECKS=@@UNIQUE_CHECKS, UNIQUE_CHECKS=0 */;
/*!40014 SET @OLD_FOREIGN_KEY_CHECKS=@@FOREIGN_KEY_CHECKS, FOREIGN_KEY_CHECKS=0 */;
/*!40101 SET @OLD_SQL_MODE=@@SQL_MODE, SQL_MODE='NO_AUTO_VALUE_ON_ZERO' */;
/*M!100616 SET @OLD_NOTE_VERBOSITY=@@NOTE_VERBOSITY, NOTE_VERBOSITY=0 */;

--
-- Table structure for table `gnss_positions`
--

DROP TABLE IF EXISTS `gnss_positions`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `gnss_positions` (
  `position_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `node_id` tinyint(3) unsigned NOT NULL,
  `received_at` datetime(3) NOT NULL,
  `latitude` decimal(10,7) NOT NULL,
  `longitude` decimal(10,7) NOT NULL,
  `altitude_m` float DEFAULT NULL,
  `satellites` tinyint(3) unsigned DEFAULT NULL,
  `hdop` float DEFAULT NULL,
  PRIMARY KEY (`position_id`),
  KEY `idx_gnss_node_time` (`node_id`,`received_at`)
) ENGINE=InnoDB AUTO_INCREMENT=8663 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_uca1400_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `message_read_receipts`
--

DROP TABLE IF EXISTS `message_read_receipts`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `message_read_receipts` (
  `packet_uid` varchar(64) NOT NULL,
  `reader_node_id` tinyint(3) unsigned NOT NULL,
  `read_after_ms` int(10) unsigned NOT NULL,
  `confirmed_at` datetime(3) NOT NULL,
  PRIMARY KEY (`packet_uid`,`reader_node_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_uca1400_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `message_receptions`
--

DROP TABLE IF EXISTS `message_receptions`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `message_receptions` (
  `reception_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `message_id` bigint(20) unsigned NOT NULL,
  `receiver_node_id` smallint(5) unsigned NOT NULL,
  `received_at` datetime(3) DEFAULT NULL,
  `confirmed_at` datetime(3) NOT NULL,
  `rssi` float DEFAULT NULL,
  `snr` float DEFAULT NULL,
  `ack_rssi` float DEFAULT NULL,
  `ack_snr` float DEFAULT NULL,
  PRIMARY KEY (`reception_id`),
  UNIQUE KEY `uq_message_receiver` (`message_id`,`receiver_node_id`),
  KEY `fk_receptions_receiver` (`receiver_node_id`),
  CONSTRAINT `fk_receptions_message` FOREIGN KEY (`message_id`) REFERENCES `messages` (`message_id`),
  CONSTRAINT `fk_receptions_receiver` FOREIGN KEY (`receiver_node_id`) REFERENCES `nodes` (`node_id`)
) ENGINE=InnoDB AUTO_INCREMENT=135 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `message_routes`
--

DROP TABLE IF EXISTS `message_routes`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `message_routes` (
  `packet_uid` varchar(64) NOT NULL,
  `receiver_node_id` tinyint(3) unsigned NOT NULL,
  `route_json` varchar(64) NOT NULL,
  `hops` tinyint(3) unsigned NOT NULL,
  `rtt_ms` int(10) unsigned NOT NULL,
  `confirmed_at` datetime(3) NOT NULL,
  PRIMARY KEY (`packet_uid`,`receiver_node_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_uca1400_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `messages`
--

DROP TABLE IF EXISTS `messages`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `messages` (
  `message_id` bigint(20) unsigned NOT NULL AUTO_INCREMENT,
  `packet_uid` varchar(80) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `sender_id` smallint(5) unsigned NOT NULL,
  `receiver_id` smallint(5) unsigned DEFAULT NULL,
  `payload` text NOT NULL,
  `created_at` datetime(3) NOT NULL,
  `sent_at` datetime(3) DEFAULT NULL,
  PRIMARY KEY (`message_id`),
  UNIQUE KEY `uq_messages_packet_uid` (`packet_uid`),
  KEY `idx_messages_created_at` (`created_at`),
  KEY `fk_messages_sender` (`sender_id`),
  KEY `fk_messages_receiver` (`receiver_id`),
  CONSTRAINT `fk_messages_receiver` FOREIGN KEY (`receiver_id`) REFERENCES `nodes` (`node_id`),
  CONSTRAINT `fk_messages_sender` FOREIGN KEY (`sender_id`) REFERENCES `nodes` (`node_id`)
) ENGINE=InnoDB AUTO_INCREMENT=139 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `node_neighbors`
--

DROP TABLE IF EXISTS `node_neighbors`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `node_neighbors` (
  `from_node_id` tinyint(3) unsigned NOT NULL,
  `to_node_id` tinyint(3) unsigned NOT NULL,
  `last_confirmed_at` datetime(3) NOT NULL,
  `last_rssi_dbm` float DEFAULT NULL,
  `last_snr_db` float DEFAULT NULL,
  `last_signal_at` datetime(3) DEFAULT NULL,
  PRIMARY KEY (`from_node_id`,`to_node_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_uca1400_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `nodes`
--

DROP TABLE IF EXISTS `nodes`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `nodes` (
  `node_id` smallint(5) unsigned NOT NULL,
  `hardware_uid` varchar(32) DEFAULT NULL,
  `name` varchar(64) NOT NULL,
  `hardware` varchar(32) NOT NULL,
  `last_seen` datetime(3) DEFAULT NULL,
  PRIMARY KEY (`node_id`),
  UNIQUE KEY `hardware_uid` (`hardware_uid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `rfc_broadcast_targets`
--

DROP TABLE IF EXISTS `rfc_broadcast_targets`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `rfc_broadcast_targets` (
  `message_id` bigint(20) unsigned NOT NULL,
  `node_id` smallint(5) unsigned NOT NULL,
  `state` varchar(24) NOT NULL DEFAULT 'prepared',
  `attempts` int(10) unsigned NOT NULL DEFAULT 0,
  `confirmed_at` datetime(3) DEFAULT NULL,
  `ack_rssi` float DEFAULT NULL,
  `ack_snr` float DEFAULT NULL,
  `result` varchar(40) DEFAULT NULL,
  PRIMARY KEY (`message_id`,`node_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Table structure for table `rfc_node_registry`
--

DROP TABLE IF EXISTS `rfc_node_registry`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `rfc_node_registry` (
  `node_id` smallint(5) unsigned NOT NULL,
  `hardware_uid` char(12) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  `first_seen` datetime(3) NOT NULL,
  `request_seen` datetime(3) NOT NULL,
  `confirmed_at` datetime(3) DEFAULT NULL,
  `boot_id` bigint(20) unsigned NOT NULL,
  `request_id` bigint(20) unsigned NOT NULL,
  `confirmed_boot` bigint(20) unsigned DEFAULT NULL,
  `rssi` float DEFAULT NULL,
  `snr` float DEFAULT NULL,
  PRIMARY KEY (`node_id`),
  UNIQUE KEY `hardware_uid` (`hardware_uid`),
  CONSTRAINT `rfc_registry_range` CHECK (`node_id` between 3 and 254)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;
/*!50003 SET @saved_cs_client      = @@character_set_client */ ;
/*!50003 SET @saved_cs_results     = @@character_set_results */ ;
/*!50003 SET @saved_col_connection = @@collation_connection */ ;
/*!50003 SET character_set_client  = utf8mb4 */ ;
/*!50003 SET character_set_results = utf8mb4 */ ;
/*!50003 SET collation_connection  = utf8mb4_uca1400_ai_ci */ ;
/*!50003 SET @saved_sql_mode       = @@sql_mode */ ;
/*!50003 SET sql_mode              = 'STRICT_TRANS_TABLES,ERROR_FOR_DIVISION_BY_ZERO,NO_AUTO_CREATE_USER,NO_ENGINE_SUBSTITUTION' */ ;
DELIMITER ;;
/*!50003 CREATE*/ /*!50017 DEFINER=`root`@`localhost`*/ /*!50003 TRIGGER IF NOT EXISTS rfc_registry_insert_node
AFTER INSERT ON rfc_node_registry
FOR EACH ROW
BEGIN
  INSERT INTO nodes
    (node_id, hardware_uid, name, hardware, last_seen)
  VALUES
    (
      NEW.node_id,
      NEW.hardware_uid,
      CONCAT('Node ', NEW.node_id),
      'Heltec V3',
      NULL
    );
END 
*/;;
DELIMITER ;
/*!50003 SET sql_mode              = @saved_sql_mode */ ;
/*!50003 SET character_set_client  = @saved_cs_client */ ;
/*!50003 SET character_set_results = @saved_cs_results */ ;
/*!50003 SET collation_connection  = @saved_col_connection */ ;
/*!50003 SET @saved_cs_client      = @@character_set_client */ ;
/*!50003 SET @saved_cs_results     = @@character_set_results */ ;
/*!50003 SET @saved_col_connection = @@collation_connection */ ;
/*!50003 SET character_set_client  = utf8mb4 */ ;
/*!50003 SET character_set_results = utf8mb4 */ ;
/*!50003 SET collation_connection  = utf8mb4_uca1400_ai_ci */ ;
/*!50003 SET @saved_sql_mode       = @@sql_mode */ ;
/*!50003 SET sql_mode              = 'STRICT_TRANS_TABLES,ERROR_FOR_DIVISION_BY_ZERO,NO_AUTO_CREATE_USER,NO_ENGINE_SUBSTITUTION' */ ;
DELIMITER ;;
/*!50003 CREATE*/ /*!50017 DEFINER=`root`@`localhost`*/ /*!50003 TRIGGER IF NOT EXISTS rfc_registry_update_seen
AFTER UPDATE ON rfc_node_registry
FOR EACH ROW
BEGIN
  IF NEW.confirmed_at IS NOT NULL
     AND NEW.confirmed_boot = NEW.boot_id THEN
    UPDATE nodes
    SET last_seen = CASE
      WHEN last_seen IS NULL
        OR last_seen < NEW.confirmed_at
      THEN NEW.confirmed_at
      ELSE last_seen
    END
    WHERE node_id = NEW.node_id
      AND hardware_uid = NEW.hardware_uid;
  END IF;
END 
*/;;
DELIMITER ;
/*!50003 SET sql_mode              = @saved_sql_mode */ ;
/*!50003 SET character_set_client  = @saved_cs_client */ ;
/*!50003 SET character_set_results = @saved_cs_results */ ;
/*!50003 SET collation_connection  = @saved_col_connection */ ;

--
-- Table structure for table `rfc_registry_lock`
--

DROP TABLE IF EXISTS `rfc_registry_lock`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!40101 SET character_set_client = utf8mb4 */;
CREATE TABLE `rfc_registry_lock` (
  `lock_id` tinyint(3) unsigned NOT NULL,
  PRIMARY KEY (`lock_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping events for database 'rfc_mesh'
--

--
-- Dumping routines for database 'rfc_mesh'
--
/*!50003 SET @saved_sql_mode       = @@sql_mode */ ;
/*!50003 SET sql_mode              = 'STRICT_TRANS_TABLES,ERROR_FOR_DIVISION_BY_ZERO,NO_AUTO_CREATE_USER,NO_ENGINE_SUBSTITUTION' */ ;
/*!50003 DROP PROCEDURE IF EXISTS `rfc_register_v1` */;
/*!50003 SET @saved_cs_client      = @@character_set_client */ ;
/*!50003 SET @saved_cs_results     = @@character_set_results */ ;
/*!50003 SET @saved_col_connection = @@collation_connection */ ;
/*!50003 SET character_set_client  = utf8mb4 */ ;
/*!50003 SET character_set_results = utf8mb4 */ ;
/*!50003 SET collation_connection  = utf8mb4_uca1400_ai_ci */ ;
DELIMITER ;;
CREATE DEFINER=`root`@`localhost` PROCEDURE `rfc_register_v1`(
  IN p_uid CHAR(12), IN p_boot BIGINT UNSIGNED,
  IN p_request BIGINT UNSIGNED, IN p_rssi FLOAT, IN p_snr FLOAT,
  IN p_allow_new BOOLEAN, IN p_manual BOOLEAN
)
BEGIN
  DECLARE v_lock TINYINT UNSIGNED;
  DECLARE v_node SMALLINT UNSIGNED;
  DECLARE EXIT HANDLER FOR SQLEXCEPTION
  BEGIN
    ROLLBACK;
    RESIGNAL;
  END;
  IF p_uid IS NULL OR BINARY p_uid NOT REGEXP '^[0-9A-F]{12}$'
     OR p_uid = '000000000000'
     OR p_boot IS NULL OR p_boot NOT BETWEEN 1 AND 4294967295
     OR p_request IS NULL OR p_request NOT BETWEEN 1 AND 4294967295 THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Invalid registration';
  END IF;
  IF p_manual=1 AND (p_allow_new IS NULL OR p_allow_new<>1) THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Manual pairing requires open V4 search';
  END IF;
  START TRANSACTION;
  SELECT lock_id INTO v_lock FROM rfc_registry_lock WHERE lock_id=1 FOR UPDATE;
  SELECT MAX(node_id) INTO v_node FROM rfc_node_registry WHERE hardware_uid=p_uid;
  IF v_node IS NULL THEN
    IF p_allow_new IS NULL OR p_allow_new<>1 THEN
      SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Pairing closed: long press V4 then V3';
    END IF;
    SET v_node=3;
    WHILE v_node<=254 AND (
      EXISTS(SELECT 1 FROM rfc_node_registry WHERE node_id=v_node)
      OR EXISTS(SELECT 1 FROM nodes WHERE node_id=v_node)
    ) DO
      SET v_node=v_node+1;
    END WHILE;
    IF v_node>254 THEN
      SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='Node ID range exhausted';
    END IF;
    INSERT INTO rfc_node_registry
      (node_id,hardware_uid,first_seen,request_seen,boot_id,request_id,rssi,snr)
      VALUES(v_node,p_uid,UTC_TIMESTAMP(3),UTC_TIMESTAMP(3),p_boot,p_request,p_rssi,p_snr);
  ELSE
    UPDATE rfc_node_registry SET request_seen=UTC_TIMESTAMP(3),boot_id=p_boot,
      request_id=p_request,rssi=p_rssi,snr=p_snr WHERE node_id=v_node;
  END IF;
  COMMIT;
  SELECT v_node AS node_id,p_uid AS hardware_uid,p_boot AS boot_id,p_request AS request_id;
END
;;
DELIMITER ;
/*!50003 SET sql_mode              = @saved_sql_mode */ ;
/*!50003 SET character_set_client  = @saved_cs_client */ ;
/*!50003 SET character_set_results = @saved_cs_results */ ;
/*!50003 SET collation_connection  = @saved_col_connection */ ;
/*!40103 SET TIME_ZONE=@OLD_TIME_ZONE */;

/*!40101 SET SQL_MODE=@OLD_SQL_MODE */;
/*!40014 SET FOREIGN_KEY_CHECKS=@OLD_FOREIGN_KEY_CHECKS */;
/*!40014 SET UNIQUE_CHECKS=@OLD_UNIQUE_CHECKS */;
/*!40101 SET CHARACTER_SET_CLIENT=@OLD_CHARACTER_SET_CLIENT */;
/*!40101 SET CHARACTER_SET_RESULTS=@OLD_CHARACTER_SET_RESULTS */;
/*!40101 SET COLLATION_CONNECTION=@OLD_COLLATION_CONNECTION */;
/*M!100616 SET NOTE_VERBOSITY=@OLD_NOTE_VERBOSITY */;

-- Dump completed on 2026-11-28  3:56:47
